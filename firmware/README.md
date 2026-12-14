# Firmware

Sketch Arduino para a ESP32-CAM AI-Thinker (câmera OV3660).

## Requisitos

| Item | Detalhe |
|---|---|
| IDE | Arduino IDE 2.x com o pacote de placas **esp32** (Espressif) |
| Placa | `AI Thinker ESP32-CAM` |
| Partição | `Huge APP (3MB No OTA/1MB SPIFFS)`, se faltar espaço |
| Velocidade serial | 115200 |

Bibliotecas (Gerenciador de Bibliotecas): **Adafruit GFX Library**, **Adafruit ST7735 and ST7789 Library**, **ArduinoJson** (7.x) e **WiFiManager** (tzapu).

## Passo a passo

1. Abra a pasta `faceaccess_esp32cam/` no Arduino IDE (o arquivo `.ino` tem o mesmo nome da pasta).
2. Copie `secrets.example.h` para `secrets.h` e preencha `AP_PASS`, `BASE_URL` e `DEVICE_KEY`.
3. Para gravar, ligue o **IO0 ao GND** (ou use a placa ESP32-CAM-MB), envie o sketch e depois **solte o IO0**.
4. Abra o Monitor Serial a 115200 para ver as mensagens.
5. No primeiro uso, conecte o celular à rede `FaceAccess-Setup` e escolha o Wi-Fi em `192.168.4.1`. Até 3 redes ficam salvas.

## Parâmetros principais

| Constante | Padrão | Função |
|---|---|---|
| `CAPTURE_INTERVAL_MS` | 3000 | intervalo entre capturas |
| `RESULT_TIMEOUT_MS` | 10500 | espera máxima pela decisão (o site nega após 10 s) |
| `RESULT_POLL_MS` | 250 | intervalo de consulta do resultado |
| `DOOR_OPEN_ALERT_MS` | 15000 | alerta de porta aberta por tempo excessivo |
| `RELAY_ACTIVE_LOW` | `true` | `true` se o módulo relé liga com nível LOW |
| `DEBUG_SERIAL` | `true` | mensagens no Monitor Serial |

O tempo de liberação do relé (`unlock_seconds`) vem da aplicação web.

## Comunicação com a aplicação

| Endpoint | Uso |
|---|---|
| `POST /device-capture` | envia o JPEG e recebe um `request_id` |
| `GET /device-result?request_id=...` | consulta `pending`, `granted`, `denied` ou `no_face` |
| `POST /device-event` | `door_opened`, `door_closed`, `door_left_open` |

Toda requisição leva o cabeçalho `x-device-key`.
