<div align="center">

# FaceAccess ESP32-CAM

**Protótipo de sistema de segurança e controle de acesso por reconhecimento facial com fechadura eletrônica**

![Plataforma](https://img.shields.io/badge/plataforma-ESP32--CAM-blue)
![Linguagem](https://img.shields.io/badge/firmware-C%2FC%2B%2B%20(Arduino)-00979D)
![Reconhecimento](https://img.shields.io/badge/reconhecimento-face--api%20no%20navegador-orange)
![Status](https://img.shields.io/badge/status-protótipo%20acadêmico-yellow)
![Licença](https://img.shields.io/badge/licença-MIT-green)

Trabalho de Conclusão de Curso · Engenharia da Computação · UNIFEITEP · Maringá, 2026

</div>

---

## Sumário

- [Visão geral](#visão-geral)
- [Como funciona](#como-funciona)
- [Resultados](#resultados)
- [Limitações e segurança](#limitações-e-segurança)
- [Estrutura do repositório](#estrutura-do-repositório)
- [Como reproduzir](#como-reproduzir)
- [Hardware](#hardware)
- [Documentação](#documentação)
- [Autoria](#autoria)
- [Licença](#licença)

## Visão geral

Chaves, senhas e cartões podem ser perdidos, compartilhados ou clonados. Este projeto avalia o reconhecimento facial como alternativa, com uma **ESP32-CAM** que captura a imagem e aciona uma **fechadura elétrica de 12 V**, e uma **aplicação web** que cadastra pessoas e decide o acesso.

| | |
|---|---|
| **Captura e acionamento** | ESP32-CAM (câmera OV3660), relé, buzzer, display TFT e sensor magnético de porta |
| **Reconhecimento** | Executado no navegador do administrador, com a biblioteca `face-api` |
| **Aplicação web** | Interface criada na plataforma Lovable: cadastro de pessoas, monitor ao vivo e registros |
| **Custo dos componentes** | R$ 299,25 |

## Como funciona

```mermaid
flowchart LR
    A[ESP32-CAM<br/>captura JPEG] -->|HTTPS + chave do dispositivo| B[Aplicação web<br/>armazena e cria solicitação]
    B --> C[Página Monitor<br/>reconhecimento com face-api]
    C -->|liberado / negado| B
    B -->|resposta| A
    A -->|liberado| D[Relé] --> E[Fechadura 12 V]
    A --> F[Display TFT]
    A --> G[Buzzer]
    H[Sensor MC-38] -->|porta aberta / fechada| A
```

1. A ESP32-CAM captura uma imagem a cada 3 s e mostra "Aguardando reconhecimento" no display.
2. A imagem JPEG é enviada por Wi-Fi à aplicação, que cria uma solicitação pendente.
3. A página Monitor compara o rosto com os cadastrados (limiar de distância 0,50).
4. A placa consulta o resultado. Se liberado, aciona o relé pelo tempo configurado e exibe "Acesso liberado" com o nome. Se negado, mantém a fechadura travada e toca o buzzer.
5. O sensor MC-38 informa abertura, fechamento e porta aberta por tempo excessivo (15 s).

## Resultados

Testes de bancada: 25 tentativas, 5 em cada um de 5 cenários.

| Indicador | Resultado |
|---|---|
| Usuário cadastrado | liberado nas 5 tentativas |
| Duas pessoas não cadastradas | negado nas 10 tentativas |
| Foto do usuário na tela de um celular | **aceita nas 5 tentativas** (sem detecção de vivacidade) |
| Tempo de resposta | mediana 1,8 s; 80 % até 2,5 s; 96 % até 5 s |
| Eventos "tempo esgotado" | 6 nos testes (acesso negado por segurança; causa não investigada) |

## Limitações e segurança

> **Este é um protótipo de bancada. Não use em ambiente real.**

- **Sem prova de vida:** uma fotografia exibida em tela foi aceita. É necessário um mecanismo contra fraudes de apresentação.
- **Amostra pequena:** 25 tentativas e poucas pessoas não permitem concluir sobre taxas de erro.
- **Dados biométricos:** imagens de rosto são dados pessoais sensíveis (LGPD). Não publique imagens de terceiros sem consentimento.
- **Segredos:** a chave do dispositivo nunca deve ser versionada. Veja [`SECURITY.md`](SECURITY.md).

## Estrutura do repositório

```text
faceaccess-esp32cam/
├── README.md                 Esta página
├── SECURITY.md               Como lidar com a chave do dispositivo
├── LICENSE                   MIT
├── firmware/
│   ├── README.md             Como compilar e gravar
│   └── faceaccess_esp32cam/
│       ├── faceaccess_esp32cam.ino
│       └── secrets.example.h Modelo dos segredos (copie para secrets.h)
├── hardware/
│   ├── README.md             Pinagem, alimentação, lista de materiais
│   └── images/               Fotos e esquemas do protótipo
├── results/
│   └── README.md             Protocolo e resumo dos testes
└── docs/
    ├── README.md             TCC e apresentação
    └── images/
```

## Como reproduzir

1. Monte o circuito conforme [`hardware/README.md`](hardware/README.md).
2. Publique a aplicação web e gere a **chave do dispositivo** em *Configurações*.
3. Copie `firmware/faceaccess_esp32cam/secrets.example.h` para `secrets.h` e preencha.
4. Compile e grave seguindo [`firmware/README.md`](firmware/README.md).
5. No primeiro uso, conecte-se à rede `FaceAccess-Setup` pelo celular e escolha o Wi-Fi.
6. Abra a página Monitor, cadastre uma pessoa e teste.

## Hardware

| Componente | Função |
|---|---|
| ESP32-CAM AI-Thinker (OV3660) | captura, Wi-Fi e acionamento |
| Módulo relé 5 V, 1 canal | aciona a fechadura |
| Fechadura elétrica 12 V | libera a porta |
| Sensor magnético MC-38 | estado da porta |
| Buzzer ativo 5 V | alertas sonoros |
| Display TFT 1,8" ST7735 | mensagens ao usuário |
| Fonte 12 V 2 A + LM2596 | alimentação (12 V e 5 V) |

Detalhes, pinagem e custos em [`hardware/README.md`](hardware/README.md).

## Documentação

- Texto completo do TCC e slides: [`docs/`](docs/README.md)
- Protocolo e números dos testes: [`results/`](results/README.md)

## Autoria

- **Autor:** Lucas Miguel Bonini da Silva
- **Orientador:** Prof. Me. Guilherme Américo Rosa
- **Instituição:** UNIFEITEP, Engenharia da Computação, Maringá, 2026

Para citar: SILVA, Lucas Miguel Bonini da. *Desenvolvimento de um protótipo de sistema de segurança e controle de acesso por reconhecimento facial com fechadura eletrônica utilizando ESP32-CAM*. Trabalho de Conclusão de Curso (Engenharia da Computação), UNIFEITEP, Maringá, 2026.

## Licença

Código sob [licença MIT](LICENSE). O texto do TCC e as imagens têm direitos reservados ao autor, salvo indicação em `docs/`.
