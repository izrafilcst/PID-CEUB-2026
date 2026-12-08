# Fiação do LFR — ESP32-S3 DevKitC-1 N16R8

Este documento descreve a referência de fiação do perfil S3 em `src/config.h`. A pinagem é
específica da DevKitC-1 N16R8; **não transfira para ela números da DevKit V1/ESP32 clássico**.
Confirme a revisão impressa na placa e os sinais nos headers antes de montar. Para peças,
alimentação geral e procedimentos que não dependem da placa, consulte o
[manual de montagem clássico](manual/MONTAGEM.md) e a [fiação clássica](WIRING.md).

## Mapa de sinais do ESP32-S3

| Função | GPIO | Destino / nota |
|---|---:|---|
| SPI MOSI | 11 | MCP3008 DIN, pino 11 |
| SPI MISO | 13 | MCP3008 DOUT, pino 12; MCP3008 em 3,3 V |
| SPI CLK | 12 | MCP3008 CLK, pino 13 |
| SPI CS | 10 | MCP3008 CS/SHDN, pino 10 |
| Motor A PWM / IN1 / IN2 | 5 / 6 / 7 | TB6612 PWMA / AIN1 / AIN2 |
| Motor B PWM / IN1 / IN2 | 15 / 16 / 17 | TB6612 PWMB / BIN1 / BIN2 |
| TB6612 STBY | 18 | HIGH habilita a ponte; pull-down externo de 10 kΩ para GND |
| Encoder esquerdo A / B | 8 / 9 | Saídas em 3,3 V |
| Encoder direito A / B | 14 / 21 | Saídas em 3,3 V |
| Botão START/CAL | 0 | Botão BOOT da placa, usado como entrada após o boot |
| Buzzer | 2 | Acione por transistor, conforme a corrente do buzzer |
| LED de status discreto | 47 | Opcional, com resistor em série; não é o RGB onboard |
| Leitura de bateria | 4 | ADC1; divisor 100 kΩ / 47 kΩ conforme `src/config.h` |

GPIO 38 e 48 (LED RGB onboard na referência) ficam sem uso. Também ficam reservados os sinais
USB nativo (GPIO 19/20), UART0 (GPIO 43/44) e pinos de flash/PSRAM Octal. O botão BOOT reaproveita
o GPIO 0 em entrada. Deixe BOOT solto ao ligar e ao resetar. Os outros strappings ficam livres.
Não os use para remapeamento sem revisar a placa e o perfil. O GPIO 4 é ADC1 para VBAT; não
ligue nele o BIN2 da fiação clássica.

### QTR-8A → MCP3008

Alimente QTR-8A, MCP3008 (VDD e VREF) e VCC lógico do TB6612 em 3,3 V. Una os dois pinos
`3.3V BYPASS` do QTR-8A, conforme o guia da Pololu. Una AGND, GND do MCP3008, GND do driver e
GND da placa. Coloque o bypass de 100 nF junto ao MCP3008.

| Sensor lógico (esquerda → direita) | MCP3008 | Saída QTR sugerida |
|---|---:|---|
| S0, extremo esquerdo | CH0 | OUT1 |
| S1 | CH1 | OUT2 |
| S2 | CH2 | OUT3 |
| S3 | CH3 | OUT4 |
| S4 | CH4 | OUT5 |
| S5 | CH5 | OUT6 |
| S6 | CH6 | OUT7 |
| S7, extremo direito | CH7 | OUT8 |

Esta é a associação lógica inicial, não uma afirmação sobre a orientação da barra instalada.
Antes de usar o carro, passe a faixa sob cada elemento individualmente com
`s3_bench_sensor_raw` e confira qual coluna muda. Se a barra estiver girada ou os cabos
cruzados, corrija o chicote ou registre e corrija a ordem no software antes de calibrar.
Confirme também valores sobre faixa e fundo, contraste dos oito canais e ruído com motores
parados e ligados. O MCP3008 é 10 bits, single-ended; use a frequência SPI configurada no
firmware e só a altere após medir a varredura e acomodação do ADC.

> Não aplique 5 V ao QTR, VREF, VDD ou DOUT do MCP3008 conectado ao ESP32-S3. VCC do TB6612 é
> lógica 3,3 V; VM recebe a alimentação dos motores. Consulte datasheets do
> [MCP3008](https://www.microchip.com/en-us/product/mcp3008), do
> [TB6612FNG](https://toshiba-semicon-storage.com/info/TB6612FNG_datasheet_en_20141001.pdf?did=10660&prodName=TB6612FNG)
> e o [guia do QTR](https://www.pololu.com/docs/0J12/all).

## Alimentação, boot e ensaio seguro

Siga as verificações do [manual de montagem](manual/MONTAGEM.md) para células, fusível, chave,
proteção contra inversão e ajuste do regulador. Antes de conectar a placa ou motores:

1. Com bateria e USB removidos, confira continuidade de GND comum e polaridade dos conectores.
   Verifique que não há curto entre GND e os trilhos de 3,3 V, 5 V e VM.
2. Ligue a fonte/regulador sem a placa e sem motores; ajuste e meça o trilho de 5 V antes de
   conectá-lo ao pino VIN/5V da DevKitC. Confira 3,3 V no trilho lógico e VM dentro da faixa
   da bateria. Use o manual do módulo e da placa para os pinos de entrada; não injete 5 V em
   3V3 nem alimente VIN e USB simultaneamente sem uma configuração permitida pelo fabricante.
3. Faça o primeiro boot com USB apenas para programação/serial e sem alimentação externa do
   carro. Confirme porta, log e reset; então desligue antes de reconectar o chicote de potência.
   A DevKitC-1 pode ser alimentada por USB conforme o guia Espressif; evite realimentar a porta
   USB pelo regulador externo. Consulte o
   [guia da DevKitC-1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html)
   e o esquema da revisão concreta.
4. Meça STBY no boot, reset e perda de alimentação: o pull-down de 10 kΩ deve mantê-lo baixo
   até o firmware inicializar as saídas e habilitar a ponte. Se isso não ocorrer, não conecte
   os motores.
5. Prenda o chassi, eleve as rodas motrizes e mantenha mãos e fios afastados. Primeiro valide
   direção e parada de cada motor em baixa demanda. Confira corrente em vazio e durante a
   sequência; interrompa se exceder limites do motor/driver, se houver travamento ou
   aquecimento anormal. Registre corrente e temperatura dos motores, TB6612, regulador e
   conectores em ensaios prolongados; respeite os limites dos respectivos datasheets.
6. Só depois de confirmar direção, encoders, sensores e parada, faça teste no piso em baixa
   velocidade, com operador pronto para desligar a chave.

## Ambientes de bancada S3

Os ambientes em `platformio.ini` herdam a placa, flash 16 MB e memória QIO/OPI de
`esp32s3_n16r8`; cada `s3_bench_*` troca o `main.cpp` pelo ensaio correspondente:

| Ambiente | Ensaio |
|---|---|
| `s3_bench_sensor_raw` | leituras brutas QTR/MCP3008 via serial |
| `s3_bench_sensor_cal` | calibração óptica |
| `s3_bench_encoder` | contagem e direção dos encoders |
| `s3_bench_velocity_cal` | calibração de velocidade |
| `s3_bench_motor` | motores e parada do driver; rodas suspensas |
| `s3_bench_differential` | movimento diferencial; rodas suspensas inicialmente |

Compile antes de gravar, por exemplo `pio run -e s3_bench_sensor_raw`; grave somente quando
fiação e alimentação estiverem revisadas: `pio run -e s3_bench_sensor_raw -t upload`. Abra
monitor serial a 115200 (`pio device monitor -b 115200`). Substitua o nome do ambiente para o
ensaio desejado. O teste de motores pode movimentar rodas: mantenha-as suspensas até verificar
sentido e parada.
