# Validação digital da variante ESP32-S3

Branch `feat/lfr-esp32s3-competicao`, baseada em `abc234c`. O escopo aprovado está na
[especificação da variante](../superpowers/specs/2026-12-07-lfr-esp32s3-competicao-design.md).
Esta verificação cobre firmware, ferramentas e geometria nominal CAD.

| Verificação | Evidência |
| --- | --- |
| Firmware nativo | 308 casos em 27 suítes. Inclui QTR deslocado, inversão lógica, cruzamento que invalida uma marca, odometria estagnada, partida sem faixa, limite de frenagem, falhas de amostra, parada e espera imóvel de 2 s. Um caso reproduz a tentativa completa com quadros e pulsos sintéticos. |
| Builds PlatformIO | `esp32dev`, `esp32s3_n16r8` e seis ambientes de bancada por placa. A tabela binária S3 valida flash de 16 MB, partições de aplicação de 6.400 KiB e partição de captura de 3.456 KiB. |
| Controle experimental | Teste de paridade entre o MLP em Python e em C++. Build S3 separado com pesos sintéticos carregados e símbolos de pesos confirmados no ELF. A branch não inclui pesos treinados. |
| CAD | 102 testes e exportação competitiva com 12 verificações. Perfil de referência com QTR inteiro, 25 mm à direita e 3 mm de altura, com envelope de 177,8 × 156,9 × 81,2 mm. [Relatório de fabricação](../../hardware/cad/out/competicao/relatorio_montagem.md) |
| Ferramentas | 133 testes Python das ferramentas e 10 testes do simulador. O dashboard passou na verificação de sintaxe JavaScript. |
| Documentação | 8 arquivos de operação e fiação verificados, sem erros de caminho, parâmetro ou ambiente. |

## Bancada e pista

Na sessão de desenvolvimento, o PlatformIO não encontrou um ESP32-S3 conectado. As 30 voltas
válidas consecutivas ainda estão sem registro em [track_runs.csv](../track_runs.csv). A
montagem real, a PSRAM, o arquivo de captura na flash, a corrente, o contraste, a latência e o
envelope de frenagem precisam ser aferidos com as peças em mãos.

1. Confirme modelo da placa, headers, cotas do suporte, sentido das rodas, ordem dos canais, PPR,
   alimentação e boot, seguindo o [guia de fiação](../WIRING_ESP32S3.md).
2. Meça desaceleração, contraste, intervalo real entre amostras e distância de parada. Use esses
   valores e o vídeo na comparação dos modos conforme o [manual de ensaio](../manual/OPERACAO_ESP32S3.md).
3. Registre a série candidata, cronometre cada tentativa externamente e preserve a evidência
   de que o corpo permaneceu sobre a faixa e o carro parou inteiro na zona. Compare tempos
   entre as configurações aprovadas. [Registro de tentativas](../track_runs.csv)
4. Capture e rotule sessões reais para avaliar o classificador em observação. [Protocolo TinyML](../TINYML_PISTA.md)
