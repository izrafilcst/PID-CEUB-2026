# LFR ESP32-S3 para RoboCore Pro — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Remontar o LFR com ESP32-S3 N16R8 e selecionar em pista a configuração de menor tempo entre as que completarem 30 voltas válidas consecutivas.

**Architecture:** Preservar o controle central da v2 e acrescentar uma estimativa da faixa em coordenadas do carro, um limite de velocidade por confiança e um controlador de tentativa. O ESP32-S3 fornece PCNT, temporização e captura de diagnóstico. CAD, mapa de sinais e instruções compartilham as referências dimensionais e elétricas.

**Tech Stack:** PlatformIO, Arduino-ESP32, C++17, Unity, Python, build123d e CSV de diagnóstico.

**Spec:** [Variante ESP32-S3 para Seguidor de Linha Pro](../specs/2026-12-07-lfr-esp32s3-competicao-design.md)

## Restrições

- ESP32-S3 N16R8 com DevKitC-1 como placa de referência até confirmar a placa física. Preservar `esp32dev` para regressão e bancada. Partir da toolchain já validada.
- QTR-8A inteiro e deslocado para a direita. Ensaio inicial a 25 mm da linha central do carro e 3 mm acima da pista. MCP3008, TB6612FNG, motores, rodas e alimentação reaproveitados conforme inventário.
- RoboCore Pro com linha de 19 ± 1 mm, raio mínimo de 100 mm e parada por pelo menos 2 s. O limite de aceite físico é 30 voltas válidas consecutivas, todas com zero saídas.
- Iniciar com ciclo de 2 ms, memória interna no caminho de controle e gravações somente fora da tentativa. O classificador começa em observação e tem autoridade limitada ao teto de velocidade.
- Usar um modelo mais capaz como advisor quando uma escolha importante depender de diagnóstico ou evidência incerta. Usar modelos leves em tarefas repetitivas com entradas e verificações delimitadas.

## Pontos de revisão

- Um pulso lateral ou um cruzamento não pode deslocar o centro estimado da faixa nem disparar a chegada.
- A posição onde o carro começa dentro da zona pode colocar a primeira marca sob o sensor. O primeiro evento de partida e seus duplicados não finalizam a volta.
- Período irregular, amostra antiga e encoder inválido não podem atrasar ou liberar frenagem indevidamente.
- Perfil clássico, calibração e dados persistidos existentes devem continuar utilizáveis. A geometria deve ser explícita por alvo.
- A inversão física da barra, as posições extremas do offset e a mudança na altura devem manter consistência entre CAD, fiação e firmware.

### Task 1: Perfil S3 e interfaces de bancada

**Arquivos:** `platformio.ini`, `src/config.h`, `src/sensors/{SensorArray,Encoder}.*`, `src/motors/MotorDriver.*`, `src/main.cpp` e os exemplos de bancada.

**Interfaces:** `esp32s3_n16r8` e ambientes S3 de sensor, motor e encoder. Manter `Encoder::getCount()`, `getDelta()` e `reset()`, `SensorArray::begin()` e `readAll(int*)`. Definir nos dois alvos o mesmo conjunto de nomes `PIN_*`.

- [ ] Registrar a falha inicial de `pio run -e esp32s3_n16r8` por ambiente ausente. Criar alvo com flash 16 MB, PSRAM OPI e partições explícitas.
- [ ] Definir a pinagem DevKitC de referência e assertivas de exclusividade e pinos proibidos. Reservar USB, UART0, strapping e pinos de flash/PSRAM. Conectar VBAT a ADC1. Usar os pinos escolhidos em todas as inicializações SPI e nos exemplos do S3.
- [ ] Testar sinais de quadratura e wrap com as suítes de encoder. No S3, configurar os dois sinais por unidade no PCNT, preservar acumulação e detectar falha de inicialização. Manter o backend por ISR do clássico.
- [ ] Inicializar STBY em nível baixo antes de configurar PWM/direção e só habilitar saídas em estado apto. Validar em bancada. Limitar o trabalho da fila de controle e medir intervalo real, duração total e atrasos do ciclo.
- [ ] Rodar `pio test -e native`, `pio run -e esp32dev -e esp32s3_n16r8` e compilar os exemplos de bancada do S3. Versionar a etapa e registrar o que exige sinal físico.

### Task 2: Geometria, estimativa e eventos ópticos

**Arquivos:** `src/strategy/LineFollower.*`, `src/strategy/TrackObservation.*`, `src/strategy/ControlLoop.*`, testes nativos de observação, linha e integração.

**Interfaces:** `TrackObservation::update(const int* normalized)` retorna posição em mm, validade, contexto de cruzamento e candidato a marca direita. `LineFollower::update` mantém o PID e publica a observação no `LineReading`. Coordenadas de canal lógicas aumentam em sentido à direita após aplicar a inversão.

- [ ] Escrever casos nativos com faixa centrada no carro, faixa deslocada, dois agrupamentos separados, todos os canais ativos, perda/reentrada e ordem invertida. O marcador isolado nunca vira a faixa principal.
- [ ] Rodar as novas suítes para observar a falha. Implementar centróide do agrupamento coerente com a última faixa, janela física dos canais e congelamento com confiança baixa. Manter o comportamento clássico com geometria centralizada.
- [ ] Alimentar o PID por erro centrado no carro e fornecer ao supervisor a observação e o contexto. Testar que perfil antigo e escalas de direção mantêm a faixa prevista.
- [ ] Rodar as suítes afetadas e depois `pio test -e native`. Versionar os testes e a integração.

### Task 3: Supervisor de velocidade, estados de largada e parada

**Arquivos:** `src/strategy/RaceAttempt.*`, `src/strategy/ControlLoop.*`, `src/strategy/RobotStateMachine.*`, `src/strategy/LapTimer.*`, `src/main.cpp` e testes de sanidade da tentativa.

**Interfaces:** `RaceAttempt::start()` zera uma tentativa. `RaceAttempt::update` recebe observação, deslocamento assinado desde a última amostra, velocidade e tempo. Retorna limite de velocidade, indicação de frenagem ou parada e estado de chegada. O firmware segue dono da autorização final ao motor.

- [ ] Testar faixa presente na primeira marca, pulso breve, cruzamento, perda ambígua, duplicata, encoder estagnado, chegada confirmada e travamento de saída após a parada.
- [ ] Rodar os testes em vermelho. Implementar confirmação de marca por duração espacial e histórico, fase de liberação da partida, guarda de distância e uma única chegada. O limite de velocidade reduz antes de saturar a direção e em perda ambígua.
- [ ] Calcular a progressão de frenagem em função da distância disponível e da desaceleração calibrada. Priorizar a parada sobre PWM, comandos remotos e qualquer saída experimental. Cronometrar a retenção da parada com encoders e invalidar dados incompletos.
- [ ] Integrar na malha real com estado de tentativa visível e perfis de competição bloqueados em movimento. Testar a parada no mesmo passo que recebe uma condição impeditiva e confirmar que o próximo ciclo não a desfaz.
- [ ] Rodar testes e ambos os builds. Versionar a etapa.

### Task 4: CAD e fiação para a remontagem

**Arquivos:** `hardware/cad/{params,assembly,build}.py`, `hardware/cad/parts/{components,sensor_bar,chicote,electronics}.py`, `hardware/cad/tests/`, exports, `docs/WIRING.md` e manual.

**Interfaces:** `Params.qtr_offset_y` representa a coordenada no sistema CAD do canal central da barra. Documentar o sinal do deslocamento físico no modelo e a conversão para o firmware. A leitura de `medidas.toml` valida o intervalo. O perfil de montagem do S3 declara dimensões de referência e campos que o operador mede.

- [ ] Escrever testes de deslocamento dos dois furos, corpo e conector, preservando a posição dos apoios. Testar a configuração central e a de competição nos limites previstos.
- [ ] Gerar barra e chicote compatíveis com a montagem deslocada, fixação da barra e envelope do DevKit ajustáveis. Verificar passagem do chicote, acesso USB, chão/rodas e envelope regulamentar.
- [ ] Executar `python -m unittest discover -s hardware/cad/tests` e `python hardware/cad/build.py` com o ambiente build123d, perfil de competição e pasta dedicada. Conferir código de saída, relatório, STL/STEP e a correspondência das cotas.
- [ ] Atualizar esquema de sinais, inventário e ordem de montagem da variante a partir do perfil realmente compilado. Registrar GPIO por GPIO e checagens antes de energizar e antes de colocar o carro no chão. Rodar `python3 tools/check_manuais.py` e versionar a etapa.

### Task 5: Telemetria, alternativas e aceite

**Arquivos:** `src/comm/Telemetry.h`, `src/main.cpp`, ferramenta de análise e repetição de dados em `tools/`, exemplos de captura e procedimento de pista.

**Interfaces:** Captura com tempo monotônico, oito canais, posição/confiança, encoders, VBAT, comando, estado de tentativa e eventos. Importação rejeita sessão incompleta ou formato incompatível. O classificador publica uma sugestão com idade e confiança.

- [ ] Exercitar captura sem alocação no ciclo, buffer cheio e exportação com o robô parado. Reter diagnóstico de atraso, idade de amostra, saturação, falhas e transições de pista.
- [ ] Fazer repetição determinística e comparar regras, árvore e rede pequena treinadas fora do robô. Separar avaliação por sessão ou pista e medir falsos negativos em curva fechada, antecedência e latência. A observação do modelo nunca altera direção, parada ou retomada. Métrica sem sessões reais é só evidência digital.
- [ ] Disponibilizar roteiro de inventário, bancada, sintonia, A/B entre controle direto e cascata e comparação de velocidades. Entregar procedimento de aceleração progressiva, abandono de uma configuração com saída, captura de uma tentativa completa e avaliação por vídeo ou cronômetro externo.
- [ ] Rodar testes nativos, builds e exemplos clássicos e S3, testes CAD, export, verificação dos manuais e ensaios reproduzidos. Registrar o SHA e as evidências. Receber os dados das 30 voltas válidas com a configuração candidata e comparar o tempo das configurações aprovadas. Registrar explicitamente o alcance dos dados de bancada e pista.
