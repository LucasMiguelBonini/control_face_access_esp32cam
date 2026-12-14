/*
 * FaceAccess - firmware ESP32-CAM (AI-Thinker / ESP32-CAM-MB, câmera OV3660)
 *
 * Fluxo:
 *   1. A cada CAPTURE_INTERVAL_MS (com a porta fechada e a fechadura travada) captura um JPEG.
 *   2. POST /device-capture  -> recebe request_id.
 *   3. GET  /device-result   -> consulta até sair de "pending" (o Monitor do site decide).
 *   4. granted -> aciona o relé por unlock_seconds e mostra "Acesso liberado" + nome no TFT.
 *      denied  -> mantém travado, mostra "Acesso negado" no TFT e toca o buzzer.
 *      no_face -> apenas pede para se aproximar (sem buzzer, sem "negado").
 *   5. MC-38 -> POST /device-event (door_opened / door_closed / door_left_open) + alerta sonoro.
 *
 * STATUS: protótipo acadêmico (TCC, UNIFEITEP). Testado em bancada com ESP32-CAM AI-Thinker + módulo relé de nível baixo.
 * Segredos (AP_PASS, BASE_URL, DEVICE_KEY) ficam em secrets.h, que NÃO é versionado (veja secrets.example.h).
 * Bibliotecas (Gerenciador de Bibliotecas): Adafruit GFX Library, Adafruit ST7735 and ST7789,
 *   ArduinoJson (7.x), WiFiManager (tzapu). Se faltar espaço: Ferramentas > Partition Scheme > "Huge APP". Placa: "AI Thinker ESP32-CAM".
 * Pinos do bloco "PINOS" conforme a ligação informada pelo autor (TFT, relé IO4, buzzer IO2, MC-38 IO12).
 */

#include <WiFi.h>
#include <WiFiManager.h>   // biblioteca "WiFiManager" (tzapu) - portal para configurar o Wi-Fi pelo celular
#include <WiFiMulti.h>     // já vem com o núcleo ESP32
#include <Preferences.h>   // já vem com o núcleo ESP32 (guarda as redes na memória flash)
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "esp_camera.h"
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// ===================== CONFIGURAÇÃO =====================
// Wi-Fi: NÃO é mais preciso escrever a rede no código. Se nenhuma rede salva for encontrada,
// a placa cria a rede AP_NAME; conecte nela pelo celular e escolha a rede (portal em 192.168.4.1).
// Guarda até MAX_NETS redes (ex.: casa e faculdade) e conecta na que estiver disponível.
const char* AP_NAME = "FaceAccess-Setup";
#include "secrets.h"   // AP_PASS, BASE_URL e DEVICE_KEY (copie secrets.example.h -> secrets.h)
const int   MAX_NETS = 3;
// URL publicada do site (sem barra no final). Os 3 endpoints ficam em /api/public/...
// Gerada em Configurações > chave do dispositivo (aparece uma única vez).

const unsigned long CAPTURE_INTERVAL_MS = 3000;   // intervalo entre tentativas
const unsigned long RESULT_TIMEOUT_MS   = 10500;  // o site nega por timeout após 10 s
const unsigned long RESULT_POLL_MS      = 250;
const unsigned long DOOR_OPEN_ALERT_MS  = 15000;  // igual ao padrão do site (15 s)
const bool RELAY_ACTIVE_LOW = true;               // true se o módulo relé liga com nível LOW
const bool DEBUG_SERIAL = true;                   // mensagens no Monitor Serial (115200)

#define LOG(...) do { if (DEBUG_SERIAL) Serial.printf(__VA_ARGS__); } while (0)

// ===================== PINOS (AJUSTE) =====================
// Câmera: pinagem fixa da AI-Thinker (não alterar).
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22
// Ligação real do protótipo (TFT com CS no GND e RESET no 3V3; sem pino para CS/RST):
//   TFT SCK=IO14, SDA(MOSI)=IO13, A0(DC)=IO15 | Relé IN=IO4 | Buzzer(+)=IO2 | MC-38=IO12 e GND
// Atenção: IO2, IO12 e IO15 são pinos de boot do ESP32. Com a ligação acima (buzzer e MC-38 para o GND, sem
// pull-up externo) funcionam, mas não ligue pull-up externo em IO12.
#define TFT_CS   -1   // CS ligado ao GND na placa
#define TFT_DC   15
#define TFT_MOSI 13
#define TFT_SCK  14
#define TFT_RST  -1   // RESET ligado ao 3V3 na placa (a biblioteca usa reset por software)
#define RELAY_PIN 4   // também é o LED de flash: acende junto com o relé
#define BUZZER_PIN 2
#define DOOR_PIN  12  // MC-38 entre o pino e o GND (INPUT_PULLUP): LOW = porta fechada

// ===================== ESTADO =====================
Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCK, TFT_RST);

bool relayOn = false;
unsigned long relayOffAt = 0;
unsigned long lastCapture = 0;
String lastRequestId = "";
unsigned long lastRequestAt = 0;

bool doorOpen = false;
unsigned long doorChangedAt = 0;
unsigned long doorOpenSince = 0;
bool leftOpenSent = false;
unsigned long lastDoorBeep = 0;

struct Result {
  bool ok = false;
  String status;   // pending | granted | denied
  String name;
  String reason;   // no_face | unknown | inactive | timeout
  int unlockSeconds = 5;
};

// ===================== UTILITÁRIOS =====================
// A fonte padrão do TFT não tem acentos: converte UTF-8 (Latin-1) para ASCII.
String toAscii(const String& s) {
  const char* up = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTs";
  const char* lo = "aaaaaaaceeeeiiiidnooooo/ouuuuyty";
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = s[i];
    if (c < 0x80) { o += (char)c; continue; }
    if (c == 0xC3 && i + 1 < s.length()) {
      uint8_t d = s[++i];
      if (d >= 0x80 && d <= 0x9F) o += up[d - 0x80];
      else if (d >= 0xA0 && d <= 0xBF) o += lo[d - 0xA0];
    }
  }
  return o;
}

void drawCentered(const String& text, int y, uint8_t size, uint16_t color) {
  int16_t x1, y1; uint16_t w, h;
  tft.setTextSize(size);
  tft.setTextColor(color);
  tft.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  tft.setCursor(max(0, (tft.width() - (int)w) / 2), y);
  tft.print(text);
}

void showMsg(const String& l1, const String& l2, uint16_t color) {
  tft.fillScreen(ST77XX_BLACK);
  drawCentered(toAscii(l1), 40, 2, color);
  if (l2.length()) drawCentered(toAscii(l2), 70, 1, ST77XX_WHITE);
}

void showIdle() { showMsg("Aguardando", "reconhecimento", ST77XX_CYAN); }

void beep(int times, int ms) {
  for (int i = 0; i < times; i++) {
    digitalWrite(BUZZER_PIN, HIGH); delay(ms);
    digitalWrite(BUZZER_PIN, LOW);  delay(ms);
  }
}

void setRelay(bool on) {
  relayOn = on;
  digitalWrite(RELAY_PIN, (on != RELAY_ACTIVE_LOW) ? HIGH : LOW);
}

// ===================== CÂMERA =====================
bool initCamera() {
  camera_config_t c = {};
  c.ledc_channel = LEDC_CHANNEL_0;
  c.ledc_timer = LEDC_TIMER_0;
  c.pin_d0 = Y2_GPIO_NUM; c.pin_d1 = Y3_GPIO_NUM; c.pin_d2 = Y4_GPIO_NUM; c.pin_d3 = Y5_GPIO_NUM;
  c.pin_d4 = Y6_GPIO_NUM; c.pin_d5 = Y7_GPIO_NUM; c.pin_d6 = Y8_GPIO_NUM; c.pin_d7 = Y9_GPIO_NUM;
  c.pin_xclk = XCLK_GPIO_NUM; c.pin_pclk = PCLK_GPIO_NUM;
  c.pin_vsync = VSYNC_GPIO_NUM; c.pin_href = HREF_GPIO_NUM;
  c.pin_sccb_sda = SIOD_GPIO_NUM; c.pin_sccb_scl = SIOC_GPIO_NUM;
  c.pin_pwdn = PWDN_GPIO_NUM; c.pin_reset = RESET_GPIO_NUM;
  c.xclk_freq_hz = 20000000;
  c.pixel_format = PIXFORMAT_JPEG;
  c.frame_size = FRAMESIZE_VGA;      // 640x480
  c.jpeg_quality = 12;   // menor número = mais nitidez e foto maior (10 a 15). Se o envio falhar, volte para 15
  c.fb_count = psramFound() ? 2 : 1;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;
  if (esp_camera_init(&c) != ESP_OK) return false;
  sensor_t* s = esp_camera_sensor_get();
  if (s && s->id.PID == OV3660_PID) {  // ajustes usuais do exemplo CameraWebServer
    s->set_vflip(s, 1);
    s->set_brightness(s, 1);
    s->set_saturation(s, -2);
  }
  if (s) {  // exposição e balanço de branco automáticos (melhor com contra-luz e pouca luz)
    s->set_whitebal(s, 1); s->set_awb_gain(s, 1);
    s->set_exposure_ctrl(s, 1); s->set_aec2(s, 1); s->set_ae_level(s, 1);
    s->set_gain_ctrl(s, 1); s->set_lenc(s, 1);
  }
  return true;
}

// ===================== REDE =====================
Preferences prefs;
WiFiMulti wifiMulti;

// Guarda a rede (a mais recente fica em primeiro) mantendo no máximo MAX_NETS.
void saveNetwork(const String& ssid, const String& pass) {
  if (ssid.length() == 0) return;
  String ss[MAX_NETS], ps[MAX_NETS];
  int n = 0;
  ss[n] = ssid; ps[n] = pass; n++;
  prefs.begin("wifi", false);
  for (int i = 0; i < MAX_NETS && n < MAX_NETS; i++) {
    String s = prefs.getString(("s" + String(i)).c_str(), "");
    if (s.length() && s != ssid) { ss[n] = s; ps[n] = prefs.getString(("p" + String(i)).c_str(), ""); n++; }
  }
  for (int i = 0; i < MAX_NETS; i++) {
    prefs.putString(("s" + String(i)).c_str(), i < n ? ss[i] : String(""));
    prefs.putString(("p" + String(i)).c_str(), i < n ? ps[i] : String(""));
  }
  prefs.end();
}

// Carrega as redes salvas no WiFiMulti. Retorna quantas existem.
int loadNetworks() {
  wifiMulti.APlistClean();
  int n = 0;
  prefs.begin("wifi", true);
  for (int i = 0; i < MAX_NETS; i++) {
    String s = prefs.getString(("s" + String(i)).c_str(), "");
    if (s.length() == 0) continue;
    String p = prefs.getString(("p" + String(i)).c_str(), "");
    wifiMulti.addAP(s.c_str(), p.c_str());
    n++;
  }
  prefs.end();
  return n;
}

void connectWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  showMsg("Conectando", "Wi-Fi...", ST77XX_YELLOW);
  WiFi.mode(WIFI_STA);
  int saved = loadNetworks();
  LOG("[wifi] redes salvas=%d\n", saved);
  if (saved > 0 && wifiMulti.run(15000) == WL_CONNECTED) {
    LOG("[wifi] conectado em %s ip=%s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
    showIdle();
    return;
  }
  // Nenhuma rede salva disponível: abre o portal de configuração (bloqueia até 120 s).
  LOG("[wifi] abrindo portal %s (senha %s) em 192.168.4.1\n", AP_NAME, AP_PASS);
  showMsg("Config Wi-Fi", AP_NAME, ST77XX_CYAN);
  WiFiManager wm;
  wm.setConfigPortalTimeout(120);
  wm.setConnectTimeout(20);
  if (wm.startConfigPortal(AP_NAME, AP_PASS)) {
    saveNetwork(WiFi.SSID(), WiFi.psk());
    LOG("[wifi] nova rede salva: %s ip=%s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
    showIdle();
  } else {
    showMsg("Sem Wi-Fi", "tentando de novo", ST77XX_RED);
  }
}

// Retorna o código HTTP (201 = ok) e preenche requestId.
// Envia a foto em blocos pequenos (CHUNK bytes). Em hotspots de celular, pacotes grandes podem ser
// descartados na rede: requisições pequenas (eventos) funcionam, mas a foto inteira falha com http=-3.
const size_t CHUNK = 512;

int sendCapture(String& requestId) {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) return -1;
  LOG("[capture] bytes=%u rssi=%d heap=%u\n", (unsigned)fb->len, (int)WiFi.RSSI(), (unsigned)ESP.getFreeHeap());

  // separa host e caminho de BASE_URL (https://host/api/public)
  String base = BASE_URL;
  int hs = base.indexOf("://") + 3;
  int ps = base.indexOf('/', hs);
  String host = base.substring(hs, ps < 0 ? base.length() : ps);
  String path = (ps < 0 ? String("") : base.substring(ps)) + "/device-capture";

  int code = -1;
  for (int attempt = 0; attempt < 2 && code != 201; attempt++) {
    WiFiClientSecure client;
    client.setInsecure();  // TLS sem validar certificado (simplifica o protótipo; ver limitações)
    client.setTimeout(15);
    if (!client.connect(host.c_str(), 443)) {
      code = -1;
      LOG("[capture] tentativa %d: sem conexao com %s\n", attempt + 1, host.c_str());
      continue;
    }
    client.setNoDelay(true);
    client.printf("POST %s HTTP/1.1\r\nHost: %s\r\nx-device-key: %s\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\nConnection: close\r\n\r\n",
                  path.c_str(), host.c_str(), DEVICE_KEY, (unsigned)fb->len);
    size_t sent = 0;
    bool ok = true;
    while (sent < fb->len) {
      size_t n = fb->len - sent;
      if (n > CHUNK) n = CHUNK;
      size_t w = client.write(fb->buf + sent, n);
      if (w == 0) { ok = false; break; }
      sent += w;
      delay(2);
    }
    if (!ok) {
      code = -3;
      LOG("[capture] tentativa %d: envio interrompido em %u/%u bytes\n", attempt + 1, (unsigned)sent, (unsigned)fb->len);
      client.stop();
      continue;
    }
    // resposta: linha de status, cabeçalhos e corpo
    unsigned long t0 = millis();
    while (!client.available() && client.connected() && millis() - t0 < 15000) delay(10);
    String status = client.readStringUntil('\n');  // ex.: "HTTP/1.1 201 Created"
    int sp = status.indexOf(' ');
    code = (sp > 0) ? status.substring(sp + 1, sp + 4).toInt() : -5;
    while (client.available()) {
      String line = client.readStringUntil('\n');
      if (line.length() <= 1) break;  // linha em branco: fim dos cabeçalhos
    }
    String body = client.readString();
    client.stop();
    if (code == 201) {
      // o corpo pode vir em "chunked": pega só o trecho entre { e }
      int i = body.indexOf('{'), j = body.lastIndexOf('}');
      if (i >= 0 && j > i) {
        JsonDocument doc;
        if (!deserializeJson(doc, body.substring(i, j + 1))) requestId = String((const char*)(doc["request_id"] | ""));
      }
      if (requestId.length() == 0) code = -6;  // 201 sem request_id: trata como falha
    } else {
      LOG("[capture] tentativa %d falhou http=%d\n", attempt + 1, code);
    }
  }
  esp_camera_fb_return(fb);
  return code;
}

// Conexão HTTPS reaproveitada entre as consultas de um mesmo ciclo (evita refazer o TLS a cada consulta).
WiFiClientSecure pollClient;
HTTPClient pollHttp;
bool pollInit = false;

Result fetchResult(const String& requestId) {
  Result r;
  if (!pollInit) { pollClient.setInsecure(); pollHttp.setReuse(true); pollHttp.setTimeout(5000); pollInit = true; }
  if (!pollHttp.begin(pollClient, String(BASE_URL) + "/device-result?request_id=" + requestId)) return r;
  pollHttp.addHeader("x-device-key", DEVICE_KEY);
  int code = pollHttp.GET();
  if (code == 200) {
    JsonDocument doc;
    if (!deserializeJson(doc, pollHttp.getString())) {
      r.ok = true;
      r.status = String((const char*)(doc["status"] | "pending"));
      r.name = String((const char*)(doc["name"] | ""));
      r.reason = String((const char*)(doc["reason"] | ""));
      r.unlockSeconds = doc["unlock_seconds"] | 5;
    }
  }
  pollHttp.end();
  return r;
}

void postEvent(const char* type) {
  if (WiFi.status() != WL_CONNECTED) return;
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(5000);
  if (!http.begin(client, String(BASE_URL) + "/device-event")) return;
  http.addHeader("x-device-key", DEVICE_KEY);
  http.addHeader("Content-Type", "application/json");
  String body = String("{\"type\":\"") + type + "\"";
  if (lastRequestId.length() && millis() - lastRequestAt < 60000) body += ",\"request_id\":\"" + lastRequestId + "\"";
  body += "}";
  int code = http.POST(body);
  LOG("[evento] %s http=%d\n", type, code);
  http.end();
}

// ===================== CICLO DE AUTENTICAÇÃO =====================
void runAuthCycle() {
  String reqId;
  int code = sendCapture(reqId);
  if (code != 201 || reqId.length() == 0) {
    LOG("[capture] FALHOU http=%d\n", code);
    showMsg("Falha no envio", "tente novamente", ST77XX_RED);
    delay(1500); showIdle();
    return;  // fail-closed: relé permanece desligado
  }
  LOG("[capture] ok request_id=%s\n", reqId.c_str());
  lastRequestId = reqId;
  lastRequestAt = millis();

  Result r;
  unsigned long t0 = millis();
  while (millis() - t0 < RESULT_TIMEOUT_MS) {
    r = fetchResult(reqId);
    if (r.ok && r.status != "pending") break;
    delay(RESULT_POLL_MS);
  }
  pollClient.stop();  // libera a memória da conexão reaproveitada

  LOG("[result] ok=%d status=%s reason=%s nome=%s em %lu ms\n", (int)r.ok, r.status.c_str(), r.reason.c_str(), r.name.c_str(), millis() - t0);
  if (r.ok && r.status == "granted") {
    showMsg("Acesso liberado", r.name, ST77XX_GREEN);
    setRelay(true);
    relayOffAt = millis() + (unsigned long)r.unlockSeconds * 1000UL;
    beep(1, 120);
  } else if (r.ok && r.status == "denied" && r.reason == "no_face") {
    showMsg("Aproxime o rosto", "da camera", ST77XX_YELLOW);
    delay(1200); showIdle();
  } else {
    String motivo = (r.reason == "inactive") ? "usuario inativo" : (r.reason == "timeout") ? "sem resposta" : "";
    showMsg("Acesso negado", motivo, ST77XX_RED);
    beep(3, 150);
    delay(1500); showIdle();
  }
}

// ===================== PORTA (MC-38) =====================
void serviceDoor() {
  bool openNow = (digitalRead(DOOR_PIN) == HIGH);  // imã afastado = aberta
  if (openNow != doorOpen && millis() - doorChangedAt > 80) {  // debounce
    doorOpen = openNow;
    doorChangedAt = millis();
    if (doorOpen) { doorOpenSince = millis(); leftOpenSent = false; postEvent("door_opened"); }
    else { postEvent("door_closed"); showIdle(); }
  }
  if (doorOpen && millis() - doorOpenSince > DOOR_OPEN_ALERT_MS) {
    if (!leftOpenSent) { leftOpenSent = true; postEvent("door_left_open"); showMsg("Porta aberta", "feche a porta", ST77XX_ORANGE); }
    if (millis() - lastDoorBeep > 2000) { lastDoorBeep = millis(); beep(2, 100); }
  }
}

void serviceRelay() {
  if (relayOn && millis() >= relayOffAt) {
    setRelay(false);
    if (!doorOpen) showIdle();
  }
}

// ===================== SETUP / LOOP =====================
void setup() {
  pinMode(RELAY_PIN, OUTPUT);
  setRelay(false);  // sempre inicia travado
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  pinMode(DOOR_PIN, INPUT_PULLUP);
  if (DEBUG_SERIAL) { Serial.begin(115200); delay(300); }
  LOG("\n[FaceAccess] iniciando\n");

  // RESET do TFT está no 3V3 (sem reset por hardware): dá tempo ao controlador e inicia duas vezes,
  // o que ajuda quando a placa reinicia sem cortar a energia. Se ainda falhar, desligue e ligue o USB.
  delay(500);
  tft.initR(INITR_BLACKTAB);  // se as cores/posição ficarem erradas, teste INITR_GREENTAB ou INITR_REDTAB
  delay(150);
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  showMsg("Iniciando", "", ST77XX_WHITE);

  if (!initCamera()) {
    showMsg("Erro camera", "reinicie", ST77XX_RED);
    while (true) delay(1000);
  }
  LOG("[camera] ok\n");
  connectWifi();
  if (strncmp(DEVICE_KEY, "COLE_AQUI", 9) == 0) {
    LOG("[ERRO] DEVICE_KEY ainda e o marcador: cole a chave gerada em Configuracoes e regrave.\n");
    showMsg("Falta a chave", "veja o codigo", ST77XX_RED);
    while (true) delay(1000);
  }
  LOG("[chave] %.6s... (%d caracteres)\n", DEVICE_KEY, (int)strlen(DEVICE_KEY));
  doorOpen = (digitalRead(DOOR_PIN) == HIGH);
  doorOpenSince = millis();
  LOG("[setup] concluido. porta=%s\n", doorOpen ? "aberta" : "fechada");
  showIdle();
}

void loop() {
  serviceDoor();
  serviceRelay();
  if (WiFi.status() != WL_CONNECTED) {
    if (!relayOn) connectWifi();  // o portal bloqueia: nunca com a fechadura liberada
    delay(500);
    return;
  }
  bool busy = relayOn || doorOpen;  // não captura com a porta liberada ou aberta
  if (!busy && millis() - lastCapture >= CAPTURE_INTERVAL_MS) {
    lastCapture = millis();
    runAuthCycle();
  }
  delay(20);
}
