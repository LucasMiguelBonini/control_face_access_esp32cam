# Resultados dos testes

## Protocolo

- 25 tentativas: 5 em cada um de 5 cenários, em bancada.
- Reconhecimento no navegador com `face-api` (limiar de distância 0,50).
- Tempo medido da captura até a decisão, incluindo rede e reconhecimento.

## Resumo

| Indicador | Resultado |
|---|---|
| Usuário cadastrado | 5 de 5 liberadas |
| Pessoas não cadastradas (duas) | 10 de 10 negadas |
| Foto do usuário no celular | 5 de 5 **aceitas** (sem prova de vida) |
| Tempo de resposta, mediana | 1.822 ms |
| Tempo de resposta, média | 2.458 ms |
| Mínimo e máximo | 1.081 ms e 7.983 ms |
| Até 2,5 s / até 5 s | 80 % / 96 % |
| "Tempo esgotado" | 6 eventos (10.647 a 12.252 ms), acesso negado por segurança |

Os dados brutos contêm imagens e nomes de pessoas e por isso **não** são publicados aqui.
