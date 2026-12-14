# Segurança

## Chave do dispositivo

O firmware autentica na aplicação web com uma **chave do dispositivo** (`DEVICE_KEY`). Quem a tiver consegue enviar capturas e eventos como se fosse a placa.

- A chave fica em `firmware/faceaccess_esp32cam/secrets.h`, que está no `.gitignore`.
- Use `secrets.example.h` apenas como modelo, sem valores reais.
- Se uma chave for publicada por engano, gere outra em *Configurações* da aplicação e regrave a placa. Apagar o commit não basta, pois o histórico do Git guarda a chave antiga.

## Dados biométricos

Imagens de rosto são dados pessoais sensíveis. Não envie ao repositório fotos de pessoas nem exportações dos registros de acesso.

## Aviso

Protótipo acadêmico, sem detecção de vivacidade. Não use para proteger ambientes reais.
