# Captura e comparação de classificadores de pista

O controle de direção, o supervisor de velocidade e a parada funcionam com o firmware padrão
`esp32s3_n16r8`. O classificador observa os sensores e registra uma previsão quando a compilação
inclui pesos treinados. A previsão é gravada no registro da tentativa.

## Capture uma tentativa

1. Use o [guia de operação](manual/OPERACAO_ESP32S3.md) para calibrar os sensores, aferir a
   odometria e começar num perfil conservador. Anote o perfil, o deslocamento, a ordem dos canais,
   o estado da bateria e as condições da pista.
2. Grave a tentativa por uma câmera fixa com referência visível de distância. Identifique as
   passagens pela partida, cruzamentos, curvas e chegada no vídeo.
3. Com o carro parado, aguarde o arquivamento em flash. Quando o buzzer estiver instalado, três
   bipes adicionais indicam sucesso e quatro indicam falha. Retire a alimentação externa antes de
   conectar o USB e confirme as opções de alimentação no [guia de fiação](WIRING_ESP32S3.md). A
   partição `race_trace` conserva a última tentativa arquivada mesmo após reiniciar. O buffer
   comporta 65.536 amostras, cerca de 131 s a 500 Hz, quando a PSRAM está disponível.
4. Abra `pio device monitor -e esp32s3_n16r8` na porta USB–UART, a 115200 baud, e envie `d`.
   Aguarde `# END_LFR_TRACE`. `# LFR_TRACE unavailable` indica ausência de arquivo legível.
5. Salve a saída bruta e confira `frames`, `dropped` e o marcador de término. A comparação por
   sessão exige captura completa. Passe o cabeçalho e as linhas, sem os delimitadores, para um
   CSV de treino. Acrescente `session` com um ID de tentativa e `label` por quadro, na ordem de
   captura. Use o vídeo sincronizado e o traçado para rotular `straight`, `wide`, `tight` ou
   `crossing`. Separe sessões de geometrias e ajustes diferentes ao preparar o conjunto de dados.

`timeUs` é relativo à largada e `periodUs` mede o tempo desde a amostra anterior. `execUs` mede a
execução completa da iteração anterior, incluindo captura e publicação de telemetria. `s0`
a `s7` estão calibrados na escala 0–1000. Os campos `ticksL` e `ticksR` têm o sinal elétrico
do encoder. `errorTenthsMm` mede a posição no referencial do carro. `flags` usa os bits 0 para
linha ambígua, 1 para cruzamento, 2 para marca direita candidata, 3 para erro e 4 para fim.
`modelLabel` segue a ordem dos rótulos listados acima. O valor 255 significa ausência de previsão.

## Compare com sessões reservadas

```bash
python3 tools/train_track_model.py dados_rotulados.csv --validation-session pista-teste-01
```

O script compara a regra simples, a árvore rasa e a rede 24 → 8 → 4 numa sessão completa
reservada da etapa de ajuste. Cada janela combina a amostra atual e a anterior. Confira a matriz
de confusão, o recall em curva fechada e quantas curvas fechadas foram classificadas como reta.
Também compare, no log e no vídeo, a antecedência entre a primeira sugestão de frear e a entrada
na curva. Converta essa antecedência para distância com os encoders e confronte-a com o ensaio de
frenagem da mesma configuração.

Para medir a rede em observação a partir de dados reais:

```bash
python3 tools/train_track_model.py dados_rotulados.csv --validation-session pista-teste-01 \
    --export src/config/TrackWeights.h
pio run -e esp32s3_n16r8
```

Compare `periodUs` e `execUs` nas mesmas condições com e sem os pesos. Observe o p95, o pior
ciclo e os ciclos acima de 2 ms. Alterar a configuração ou a geometria da barra influencia a
validade do modelo. Para o aceite na pista, aplique as regras do
[protocolo de voltas](manual/OPERACAO_ESP32S3.md).
