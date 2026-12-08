# Relatório de montagem — LFR ESP32-S3 competição

Gerado por `hardware/cad/build.py`. Massas impressas estimadas (PETG 1.27 g/cm³, preenchimento 60%). Massas compradas estimadas até a pesagem, com referência em `specs.py` e no TOML.

## Verificações

| Verificação | Critério | Valor | Resultado |
|-------------|----------|-------|-----------|
| Interferência entre peças e envelopes | volume de interseção ≤ 0.001 mm³ em todo par | nenhuma | ✔ |
| Folga mínima das rodas | ≥ 0.5 mm | 0.60 mm | ✔ |
| Carga nos patins | 10%–20% do peso | 16.1% | ✔ |
| Não empina (CG à frente do eixo) | x_CG ≥ 0,3 × z_CG | x_CG = 13.7 mm, 0,3 × z_CG = 6.9 mm | ✔ |
| Vão livre | ≥ 4.0 mm (exceto rodas, patins e QTR-8A) | 5.00 mm (base) | ✔ |
| Face do sensor ao chão | 3.0 ± 0.1 mm | 3.00 mm | ✔ |
| Patins e O-rings tocam o chão | z mín = 0 ± 0.01 mm | patim E 0.000, patim D 0.000, O-ring E 0.000, O-ring D 0.000 | ✔ |
| Envelope montado | ≤ 250 × 250 × 200 mm | 177.8 × 156.9 × 81.2 mm | ✔ |
| Acesso — USB/UART | volume de manobra livre | livre | ✔ |
| Acesso — USB nativa | volume de manobra livre | livre | ✔ |
| Acesso — headers J1/J3 | volume de manobra livre | livre | ✔ |
| Acesso — chave | volume de manobra livre | livre | ✔ |

## Folgas por par (abaixo de 2 mm)

Distância mínima entre cada par de peças impressas, rodas e envelopes dos componentes. 0,000 = contato de apoio ou encosto previsto (a interferência está nas verificações).

| Peça A | Peça B | Folga (mm) |
|--------|--------|------------|
| DevKitC-1 | antena DevKitC-1 | 0.000 |
| DevKitC-1 | fita DevKitC-1 | 0.000 |
| QTR-8A | conector do QTR-8A | 0.000 |
| barra de sensores | QTR-8A | 0.000 |
| barra de sensores | patim D | 0.000 |
| barra de sensores | patim E | 0.000 |
| base | abraçadeira do porta-fusível | 0.000 |
| base | barra de sensores | 0.000 |
| base | cabeça M3 barra D | 0.000 |
| base | cabeça M3 barra E | 0.000 |
| base | motor D | 0.000 |
| base | motor E | 0.000 |
| base | perfboard | 0.000 |
| base | suporte 2×18650 | 0.000 |
| conector do QTR-8A | chicote do QTR-8A | 0.000 |
| perfboard | chicote do QTR-8A | 0.000 |
| suporte DevKitC-1 | fita DevKitC-1 | 0.000 |
| suporte DevKitC-1 | perfboard | 0.000 |
| abraçadeira D | motor D | 0.100 |
| abraçadeira E | motor E | 0.100 |
| base | chicote do QTR-8A | 0.100 |
| suporte 2×18650 | chicote do QTR-8A | 0.200 |
| base | abraçadeira D | 0.300 |
| base | abraçadeira E | 0.300 |
| barra de sensores | chicote do QTR-8A | 0.500 |
| barra de sensores | conector do QTR-8A | 0.500 |
| base | roda D | 0.600 |
| base | roda E | 0.600 |
| roda D | motor D | 0.600 |
| roda E | motor E | 0.600 |
| abraçadeira D | roda D | 0.906 |
| abraçadeira E | roda E | 0.906 |
| suporte DevKitC-1 | DevKitC-1 | 1.000 |
| barra de sensores | cabeça M3 barra D | 1.118 |
| barra de sensores | cabeça M3 barra E | 1.118 |
| abraçadeira D | suporte 2×18650 | 1.500 |
| abraçadeira E | suporte 2×18650 | 1.500 |
| motor D | chicote do QTR-8A | 1.500 |
| motor E | chicote do QTR-8A | 1.500 |

## Números do modelo

| Grandeza | Valor |
|----------|-------|
| Massa total | 239 g |
| CG (x, y, z) | (13.7, -0.1, 22.9) mm — origem no eixo motriz, no chão |
| Carga nos patins | 16.1% do peso (meta 10–20 %) |
| Lookahead (sensores → eixo) | 85 mm |
| Roda (diâmetro com O-ring) | 40.9 mm |
| O-ring | 34 × 3.0 mm, fundo do canal ⌀35.02 mm |
| Velocidade estimada | 1.03 m/s (N20 600 RPM @ 6 V, limite médio do motor 6.0 V, carga 80%) |
| Aceleração a meia velocidade | 10.0 m/s² |
| Folga mínima das rodas | 0.60 mm |
| Envelope | 178 × 157 × 81 mm |

## Massas

| Item | g |
|------|---|
| base | 38.9 |
| abraçadeira E | 0.6 |
| abraçadeira D | 0.6 |
| barra de sensores | 18.3 |
| patim E | 0.3 |
| patim D | 0.3 |
| suporte DevKitC-1 | 5.2 |
| roda E | 3.2 |
| roda D | 3.2 |
| N20 esquerdo | 10.5 |
| N20 direito | 10.5 |
| 2 células 18650 | 92.0 |
| Suporte 2×18650 | 12.0 |
| QTR-8A | 3.1 |
| Eletrônica no perfboard | 17.3 |
| Fios e parafusos | 10.0 |
| O-rings | 1.0 |
| ESP32-S3 DevKitC-1 (estimado) | 12.0 |

## Peças para imprimir

| Arquivo | Quantidade |
|---------|------------|
| `base.stl` | 1 |
| `abracadeira_E.stl` | 1 |
| `abracadeira_D.stl` | 1 |
| `barra_sensores.stl` | 1 |
| `patim.stl` | 2 |
| `calco.stl` | 12 |
| `calco_lingua.stl` | 6 |
| `roda.stl` | 2 |
| `cupom.stl` | 1 |
| `cupom_chave.stl` | 1 |
| `suporte_devkitc.stl` | 1 |

## Fixadores

Comprimentos conferidos contra os furos do modelo (rosca útil ≥ 3 mm, ponta a ≥ 0.3 mm do fundo).

| Qtd. | Item | Onde |
|------|------|------|
| 2 | M3 cabeça chata ISO 10642 (sextavado interno), × 8 (0–4 calços); × 10 (5–6 calços) | base → insertos da língua da barra, por baixo, no escareado de 90° |
| 6 | inserto térmico M3 (OD 4,0 × 5,7 mm) | 4 colunas do perfboard + 2 na língua da barra |
| 4 | M3 × 6 cabeça cilíndrica ou panela | perfboard → insertos das colunas |
| 4 | M2 × 8 autoatarraxante | abraçadeiras do N20 → berço da base |
| 2 | M2 autoatarraxante, × 12 (0–2 calços); × 14 (3–6 calços) | patins, de cima para baixo pela barra (com os calços) |
| 2 | M2 × 8 autoatarraxante cabeça baixa | QTR-8A → postes da barra (a cabeça fica sob a placa do QTR) |
| 2 | M2 × 4 autoatarraxante (opcional) | trava radial das rodas |
| 1 | abraçadeira de nylon 2,5 mm (≤ 1,2 mm de espessura) | porta-fusível, pelos rasgos e pelo rebaixo sob a base |
| 2 | inserto térmico M3 (OD 4,0 × 5,7 mm) | fundo do suporte do DevKitC-1 |
| 2 | M3 × 6 de cabeça baixa | perfboard → suporte do DevKitC-1, por baixo |

## Ligação do QTR-8A

- Barra de pinos 8×2 ou 11×1 de 2,54 mm soldada **por cima** do QTR, que monta com a borda dos pinos para trás. O conector fêmea sai pela janela da viga da barra (envelope de 16.5 mm acima da placa, verificado contra interferência).
- Chicote de 11 fios AWG 30 (⌀ ≤ 0,6 mm, uma camada): volta por cima da língua, desce pelo rasgo na ponta de trás da língua (e do calço da língua), corre no canal de 7 × 1.8 mm no topo da base, por baixo do suporte 2×18650 e das paredes do berço, e sobe entre os conectores dos N20 até o perfboard.

## Geometria e montagem da variante

- X aponta para a frente. Y aponta para a esquerda. Z parte do chão. No firmware, a coordenada lateral positiva aponta para a direita.
- Centro do QTR em Y = -25.0 mm no CAD (+25.0 mm no firmware), avanço de 85.0 mm e altura óptica de 3.0 mm com 0 calço(s) de 0,5 mm por ponto de apoio. A janela, os postes e o chicote acompanham o corpo inteiro da placa.
- Ajuste lateral de 0 a 30 mm para a direita e avanço de 80 a 95 mm pelo TOML e reimpressão da barra. O par de patins continua simétrico e a fixação da língua na base continua na mesma posição. A tabela lista calços suficientes para o curso completo. Para subir a face óptica até 6 mm, coloque calços em igual número na língua e nos dois patins e revise o comprimento dos parafusos. Ao mudar `sensor_altura` no TOML, regenere a barra e os patins.
- O chicote sobe pelo conector, cruza a viga acima da abertura e desce pelo rasgo central antes de passar sob a bateria. Sobe entre os N20 e chega à borda dianteira do perfboard. Confira com o conector real o raio da dobra, a folga para retirada e a retenção dos fios junto à língua.

## Suporte provisório do DevKitC-1 N16R8

- O PCB de referência mede 62.74 × 25.40 mm. Há 22.86 mm entre os centros das fileiras J1 e J3. O N16R8 designa a configuração de memória do módulo no DevKitC-1. [Desenho Espressif v1.1](https://dl.espressif.com/dl/schematics/esp_idf/DXF_ESP32-S3-DevKitC-1_V1.1_20220429.pdf)
- Os dois USBs apontam para a traseira. Encaixe os dois insertos M3 pelo fundo do suporte e prenda-o no centro do perfboard pelos dois furos a ±8 mm do centro no eixo X. Use a face adesiva do suporte voltada para a mesa de impressão. Reserve espaço sob os dois furos para as cabeças dos parafusos.
- Use fita adesiva isolante entre o topo plano do suporte e o centro do lado inferior do DevKit. Deixe as fileiras dos headers, os botões e a antena livres. Os envelopes do perfboard representam volumes de acomodação para MCP3008, TB6612FNG e MP1584.
- Confirme revisão da placa, espessura do PCB povoado, projeção da antena, altura dos headers com os plugues, carcaça e alívio de tração USB, fita e massa. Ajuste as cotas em `medidas_competicao.toml` antes de liberar a impressão. Confirme também o acionamento da chave com os fios de potência instalados.
- As projeções superior e lateral estão nos SVGs de montagem. A geometria 3D com envelopes está em `assembly.step`. A colocação definitiva dos componentes no perfboard, a distribuição de carga, as folgas dinâmicas, a retenção do suporte e a altura óptica exigem medição no carro real.
