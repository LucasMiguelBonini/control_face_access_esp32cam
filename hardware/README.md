# Hardware

## Pinagem da ESP32-CAM

| Periférico | Pino do periférico | GPIO |
|---|---|---|
| Módulo relé | IN | **IO4** (também aciona o LED de flash) |
| Buzzer ativo | + | **IO2** |
| Sensor MC-38 | um terminal (outro no GND) | **IO12** (`INPUT_PULLUP`, LOW = porta fechada) |
| Display TFT ST7735 | SCK | **IO14** |
| Display TFT ST7735 | SDA / MOSI | **IO13** |
| Display TFT ST7735 | A0 / DC | **IO15** |
| Display TFT ST7735 | CS | GND |
| Display TFT ST7735 | RESET | 3V3 |

Todos os GND (ESP32-CAM, relé, buzzer, TFT, MC-38 e fonte) devem estar no **mesmo terra**.

## Alimentação

```text
Fonte 12 V / 2 A
   ├── Relé (COM/NA) ── Fechadura 12 V
   └── LM2596 (ajustado em 5,0 V) ── ESP32-CAM (5V), relé, buzzer, TFT
```

- **Ajuste o LM2596 em 5,0 V com um multímetro antes de ligar a ESP32-CAM.**
- O módulo relé é de nível baixo: `IN` em GND liga, `IN` em VCC desliga.
- Ligação da fechadura: o positivo da fonte no `COM` e a fechadura no `NA`, se ela libera ao ser energizada. Fechaduras que seguram a porta energizadas (tipo eletroímã) usam o `NF`.
- Fechaduras indutivas podem gerar picos; um diodo em antiparalelo nos terminais protege o contato do relé.

## Lista de materiais

| Item | Componente | Preço (R$) |
|---|---|---|
| 1 | ESP32-CAM-MB CH340G + câmera OV3660 | 49,30 |
| 2 | Sensor magnético MC-38 | 7,50 |
| 3 | Módulo relé 5 V, 1 canal | 17,80 |
| 4 | Fechadura elétrica 12 V | 127,58 |
| 5 | Buzzer ativo 5 V | 2,50 |
| 6 | Display TFT 1,8" ST7735 SPI (128x160) | 17,57 |
| 7 | Fonte 12 V 2 A bivolt | 20,00 |
| 8 | Regulador step down LM2596 | 9,90 |
| 9 | Kit jumpers + protoboard 400 pontos | 17,80 |
| 10 | Mini porta com maçaneta (simulacro) | 22,40 |
| 11 | Cabo USB Tipo C | 6,90 |
| | **Total** | **299,25** |

## Montagem

Coloque aqui as fotos e o esquema em `images/` (por exemplo `prototipo.jpg`, `ligacoes.jpg`, `diagrama.png`) e referencie-as:

```markdown
![Protótipo montado](images/prototipo.jpg)
```
