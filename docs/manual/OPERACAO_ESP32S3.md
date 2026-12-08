# Operação do LFR — ESP32-S3

Guia de ensaio para a referência DevKitC-1 N16R8. A ordem de segurança, interface BLE e
parâmetros comuns seguem o [manual de operação clássico](OPERACAO.md); a fiação e os ensaios
de placa estão em [WIRING_ESP32S3.md](../WIRING_ESP32S3.md). Não use a pinagem clássica no
S3.

## Preparação progressiva

1. Confira a placa e o chicote pela tabela S3 de [fiação](../WIRING_ESP32S3.md). Inspecione
   bateria, chave, fusível, conectores, trilhos e resistor de pull-down em STBY. Comece com
   rodas suspensas. Retire a alimentação antes de mudar conexões.
2. Compile o firmware de referência com `pio run -e esp32s3_n16r8`. Para a bancada, use primeiro
   `s3_bench_sensor_raw`, depois `s3_bench_sensor_cal`, `s3_bench_encoder`,
   `s3_bench_velocity_cal`, `s3_bench_motor` e `s3_bench_differential`, conforme o estágio
   físico alcançado. Comandos e comportamento esperado estão em
   [WIRING_ESP32S3.md](../WIRING_ESP32S3.md). Registre leituras, erros, corrente e temperatura;
   não avance se boot, contraste, contagem ou parada estiverem inconsistentes.
3. Calibre os oito sensores em piso e faixa, movendo cada sensor sobre ambos. Verifique a
   correspondência de CH0 com o lado esquerdo lógico antes de salvar calibração. Em seguida,
   confirme cada encoder girando uma roda por vez e faça a calibração de velocidade exigida
   pelo modo cascata. Calibrações e comandos BLE comuns estão no
   [manual clássico, seções 3, 5 e 9](OPERACAO.md).
4. Com rodas ainda suspensas, confira que um comando de parada interrompe ambos os motores e
   que STBY retorna ao estado inativo ao desligar/resetar. Só então teste em piso plano, em
   baixa velocidade, com área livre e chave acessível.
5. Aumente a velocidade em passos pequenos. Em cada passo, confira tracking em reta, curva à
   esquerda e à direita, resposta dos encoders, ciclos perdidos, tensão da bateria e distância
   necessária para parar. Registre configuração, bateria, pista, temperatura e alterações. Se
   houver saída da faixa, leitura perdida, erro, aquecimento ou frenagem inconsistente, pare,
   corrija e repita em velocidade inferior.

## Geometria e posicionamento inicial

Use uma zona de partida/chegada de 1 m com a marca de 19 mm **ao longo do percurso** por 40 mm
**transversalmente ao percurso**, escala 1:1. Verifique a medida impressa com régua antes de
colar; não redimensione o desenho. Registre em foto ou vídeo a marca, a escala e a referência
usada para posicionar o carro.

Como ponto inicial de ensaio, coloque a barra QTR aproximadamente **500 mm antes da marca
direita de partida**, medidos ao longo do sentido de circulação dentro da zona de 1 m. Essa
posição é uma referência para começar a observar detecção e parada. Registre a posição da barra e
verifique que o corpo do robô permanece sobre a faixa.
Mantenha iguais posição, sentido, pneus e condição de bateria ao comparar configurações.

## Ensaios de odometria e freio

- **Odometria:** com rodas suspensas, gire uma roda e depois ambas por distâncias marcadas no
  piso. Compare contagens e sentido de cada encoder; calibre os pulsos por volta do eixo de
  saída. No piso, compare distância estimada e régua em velocidade baixa e depois em mais de
  uma velocidade. Registre deriva ao longo da volta, superfície, carga da bateria e configuração.
- **Freio:** numa reta limpa, repita aproximações a uma marca em velocidades e tensões de
  bateria diferentes. Meça distância desde o início da frenagem até repouso; repita o ensaio
  para parada por coast e brake quando ambos forem aplicáveis. Registre condição, distância,
  repetição e qualquer desvio. Não trate uma medição isolada como limite confiável; defina a
  margem de parada a partir da dispersão observada.
- **Pista:** use reta, curvas à esquerda/direita, curva de menor raio disponível, cruzamento,
  perda recuperável de linha e a zona marcada. Grave vídeo contínuo ou obtenha observação
  verificável da volta e da parada. Um traçado reservado, não usado em ajuste, é necessário
  para avaliar generalização; se só houver pista fixa, declare essa limitação no relatório.

## Série de aceite e registro CSV

O aceite exige pelo menos **30 voltas válidas consecutivas por configuração candidata**.
Uma tentativa válida não saiu da faixa, terminou em parada autônoma dentro da zona e sobre a
linha por pelo menos 2,0 s, tem tempo medido e aponta para evidência verificável. Qualquer
tentativa inválida interrompe a série daquela configuração. Para concluir a elegibilidade,
valide também no vídeo ou observação os limites da faixa e a parada; o programa só aplica os
campos registrados e não inspeciona evidência física.

Acrescente uma linha por tentativa, mantendo o cabeçalho e a ordem cronológica em
[`docs/track_runs.csv`](../track_runs.csv):

```csv
session,configuration,attempt,elapsed_s,left_track,autonomous_stop,stop_on_line,stop_within_zone,stop_hold_s,evidence
ensaio-01,perfil-a,1,12.43,false,true,true,true,2.1,video/ensaio-01.mp4#t=00:12
```

Use `true`/`false` em minúsculas para os quatro campos booleanos. `left_track=false` significa
nenhuma saída. O número da tentativa deve crescer dentro da sessão; tempo decorrido precisa ser
positivo e finito. `evidence` é uma referência ao vídeo, arquivo ou anotação revisável. Registre
tentativas inválidas também; campos de medição ausentes podem ficar vazios, mas a tentativa
continua inválida e reinicia a série. Não invente tempos para preencher lacunas.

Analise o arquivo com Python 3:

```bash
python3 tools/track_acceptance.py docs/track_runs.csv
```

A saída mostra taxa de voltas válidas, melhor tempo e mediana entre válidas, maior série válida
consecutiva e a configuração elegível mais rápida. A comparação classifica pelo melhor tempo
entre configurações elegíveis, usando mediana como desempate. A elegibilidade exige série de ao
menos 30; CSV só com cabeçalho não é evidência de aprovação. Use a mesma definição de configuração
ao agrupar tentativas e não compare tempos obtidos em condições diferentes sem registrar a
mudança.

## Estados, observação de pista e TinyML

Os estados implementados do firmware são `IDLE`, `CALIBRATING`, `READY`, `ARMED`, `RUNNING` e
`ERROR`, além de `FINISHED`. A calibração válida permite `READY`; o comando/gesto de partida
conduz a `ARMED`, e o temporizador inicia `RUNNING`. A parada de volta confirmada conduz a
`FINISHED`. Falhas de linha, bateria, sobrecarga de laço, encoder ou tentativa de corrida levam
a `ERROR`; o código 6 indica falha da tentativa de corrida (ERRO 6). O LED, os bipes, os demais
códigos de erro e a operação BLE comum estão descritos no
[manual clássico, seções 2, 3, 4 e 11](OPERACAO.md); consulte-o para interpretação detalhada.

O perfil de fábrica inicia com modo competição `lock=1`: enquanto armado ou correndo, os
comandos BLE são recusados. Mantenha esse bloqueio na validação de pista; para configurar,
pare o carro e faça os ajustes em estado inativo. Veja o
[manual clássico, seções 5 e 12](OPERACAO.md) para o comportamento detalhado do bloqueio.

A tentativa de corrida procura a marca de partida/chegada e só termina após o carro parar
autonomamente, manter-se sobre a linha por pelo menos 2,0 s e caber inteiro dentro da zona. Para
aceite físico, verifique no vídeo a sobreposição do corpo com a linha durante todo o trajeto e a
parada do carro inteiro dentro da zona de 1 m. O estado `FINISHED` indica conclusão do ciclo de
corrida do firmware; confirme também as condições físicas e o registro de evidência antes de
marcar a tentativa como válida.

## Geometria do carro e ajuste

Os campos do grupo BLE `geom` controlam a geometria usada na observação e no encerramento da
tentativa. Os valores abaixo são iniciais: `decMmS2` é provisório até medição no carro real.

| Campo | Inicial | Significado / faixa |
|---|---:|---|
| `barOfs` (`barOffset`) | 25 mm | Deslocamento lateral da barra; positivo à direita; 0–30 mm |
| `barAdv` (`barAhead`) | 85 mm | Avanço da barra QTR em relação ao eixo motriz; 80–95 mm como ajuste mecânico inicial |
| `wheelMm` | 40,9 mm | Diâmetro efetivo da roda sob carga; medir |
| `frontMm` | 100 mm | Eixo motriz à extremidade dianteira |
| `rearMm` | 85 mm | Eixo motriz à extremidade traseira; verificar espaço do cabo |
| `decMmS2` | 650 mm/s² | Desaceleração usada no planejamento da aproximação; provisória, medir |
| `lapMax` | 65.000 mm | Limite de odometria entre marcas; reduza para o traçado conhecido mais a margem de erro medida |

O grupo `geom` pode ser ajustado por BLE usando as chaves indicadas acima, conforme a seção 5 do
[manual clássico](OPERACAO.md), com o carro parado. O offset lateral de 0–30 mm requer
reimpressão/ajuste da peça da barra; o avanço inicial de 80–95 mm também deve ser conferido no
suporte e no chicote. A altura óptica começa em 3 mm e deve ser acertada com calços de 3–6 mm,
conferindo folga dinâmica e leitura nos oito canais. Registre as medidas reais antes de comparar
configurações. Consulte o [relatório de montagem da competição](../../hardware/cad/out/competicao/relatorio_montagem.md)
para as cotas iniciais. O firmware limita a tensão média estimada nos N20 a 6 V por PWM,
escalando os dois lados juntos. Confira corrente e temperatura em bancada.

O registro da tentativa guarda canais, odometria, comando, eventos de pista e previsão TinyML.
O campo BLE `trace` vale 1 de fábrica e pode ser desligado para comparar o tempo de execução do
controle sem captura. Consulte [captura e comparação TinyML](../TINYML_PISTA.md) para exportar,
rotular e avaliar as sessões.
