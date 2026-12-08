#!/usr/bin/env python3
"""Gera hardware/cad/out/: STL (orientação de impressão), STEP (montagem) e relatório.

Uso: .venv/bin/python build.py [--perfil v2|competicao] [--medidas outro.toml]
                              [--calcos 0] [--saida pasta]

Roda as verificações da spec §5.8 (interferência, folga das rodas, carga nos patins, vão
livre, altura do sensor, envelope) e grava ✔/✘ por item no relatório. Se alguma falhar,
exporta mesmo assim, para inspeção, põe a faixa "NÃO IMPRIMIR" no relatório e sai com
código 1. Medida inválida no TOML: mensagem de erro, nada exportado, código 2.
"""
from __future__ import annotations

import argparse
import sys
from copy import copy
from pathlib import Path

from build123d import Compound, ExportSVG, export_step, export_stl

import assembly
import printability as pr
from params import CAD_DIR, FAIXAS_COMPETICAO, Params, carregar
from parts import (chicote, components, electronics, fixadores, motor_clamp, tolerance_coupon,
                   wheel)
from parts.common import na_mesa

QUANTIDADE = {"base": 1, "abracadeira_E": 1, "abracadeira_D": 1, "barra_sensores": 1,
              "patim": 2, "calco": 4, "calco_lingua": 2, "roda": 2, "cupom": 1,
              "cupom_chave": 1}
QUANTIDADE_COMPETICAO = {
    **QUANTIDADE,
    "calco": 2 * fixadores.MAX_CALCOS,
    "calco_lingua": fixadores.MAX_CALCOS,
    "suporte_devkitc": 1,
}
LIMITE_FOLGAS = 2.0   # mm — pares mais próximos que isto entram na tabela de folgas


def _pecas(p: Params, calcos: int) -> dict[str, tuple]:
    """nome → (peça na montagem, peça na mesa)."""
    imp = assembly.pecas_impressas(p, calcos)
    rodas = assembly.rodas(p)
    pecas = {
        "base": (imp["base"], pr.na_orientacao("base", p)),
        "abracadeira_E": (imp["abraçadeira E"],
                          na_mesa(imp["abraçadeira E"], motor_clamp.ROT_IMPRESSAO)),
        "abracadeira_D": (imp["abraçadeira D"],
                          na_mesa(imp["abraçadeira D"], motor_clamp.ROT_IMPRESSAO)),
        "barra_sensores": (imp["barra de sensores"], pr.na_orientacao("barra de sensores", p)),
        "patim": (imp["patim E"], pr.na_orientacao("patim", p)),
        "calco": (pr.PECAS["calço"][0](p), pr.na_orientacao("calço", p)),
        "calco_lingua": (pr.PECAS["calço língua"][0](p), pr.na_orientacao("calço língua", p)),
        "roda": (rodas["roda E"], pr.na_orientacao("roda", p)),
        "cupom": (tolerance_coupon.fazer(p), na_mesa(tolerance_coupon.fazer(p),
                                                     tolerance_coupon.ROT_IMPRESSAO)),
        "cupom_chave": (tolerance_coupon.chave_teste(),
                        na_mesa(tolerance_coupon.chave_teste(), tolerance_coupon.ROT_IMPRESSAO)),
    }
    if p.competicao:
        suporte = imp["suporte DevKitC-1"]
        pecas["suporte_devkitc"] = (suporte, na_mesa(suporte, electronics.ROT_IMPRESSAO_DEVKIT))
    return pecas


def _relatorio_competicao(p: Params, calcos: int) -> list[str]:
    return [
        "## Geometria e montagem da variante",
        "",
        "- X aponta para a frente. Y aponta para a esquerda. Z parte do chão. "
        "No firmware, a coordenada lateral positiva aponta para a direita.",
        f"- Centro do QTR em Y = {p.qtr_offset_y:+.1f} mm no CAD "
        f"({-p.qtr_offset_y:+.1f} mm no firmware), avanço de {p.lookahead:.1f} mm e altura "
        f"óptica de {p.sensor_altura + calcos * components.CALCO_T:.1f} mm com "
        f"{calcos} calço(s) de 0,5 mm por ponto de apoio. A janela, os postes e o chicote "
        "acompanham o corpo inteiro da placa.",
        "- Ajuste lateral de 0 a 30 mm para a direita e avanço de 80 a 95 mm pelo TOML e "
        "reimpressão da barra. O par de patins continua simétrico e a fixação da língua na base "
        "continua na mesma posição. A tabela lista calços suficientes para o curso completo. "
        "Para subir a face óptica até 6 mm, coloque calços em igual "
        "número na língua e nos dois patins e revise o comprimento dos parafusos. Ao mudar "
        "`sensor_altura` no TOML, regenere a barra e os patins.",
        "- O chicote sobe pelo conector, cruza a viga acima da abertura e desce pelo rasgo "
        "central antes de passar sob a bateria. Sobe entre os N20 e chega à borda dianteira "
        "do perfboard. Confira com o conector real o raio da dobra, a folga para retirada e "
        "a retenção dos fios junto à língua.",
        "",
        "## Suporte provisório do DevKitC-1 N16R8",
        "",
        f"- O PCB de referência mede {p.devkit_l:.2f} × {p.devkit_w:.2f} mm. Há "
        f"{p.devkit_headers_dist:.2f} mm entre os centros das fileiras J1 e J3. O N16R8 "
        "designa a configuração de memória do módulo no DevKitC-1. "
        "[Desenho Espressif v1.1](https://dl.espressif.com/dl/schematics/esp_idf/"
        "DXF_ESP32-S3-DevKitC-1_V1.1_20220429.pdf)",
        "- Os dois USBs apontam para a traseira. Encaixe os dois insertos M3 pelo fundo do "
        "suporte e prenda-o no centro do perfboard pelos dois furos a ±8 mm do centro no eixo "
        "X. Use a face adesiva do suporte voltada para a mesa de impressão. Reserve espaço "
        "sob os dois furos para as cabeças dos parafusos.",
        "- Use fita adesiva isolante entre o topo plano do suporte e o centro do lado inferior "
        "do DevKit. Deixe as fileiras dos headers, os botões e a antena livres. Os envelopes do "
        "perfboard representam volumes de acomodação para MCP3008, TB6612FNG e MP1584.",
        "- Confirme revisão da placa, espessura do PCB povoado, projeção da antena, altura dos "
        "headers com os plugues, carcaça e alívio de tração USB, fita e massa. Ajuste as cotas "
        "em `medidas_competicao.toml` antes de liberar a impressão. Confirme também o "
        "acionamento da chave com os fios de potência instalados.",
        "- As projeções superior e lateral estão nos SVGs de montagem. A geometria 3D com "
        "envelopes está em `assembly.step`. A colocação definitiva dos "
        "componentes no perfboard, a distribuição de carga, as folgas dinâmicas, a retenção "
        "do suporte e a altura óptica exigem medição no carro real.",
    ]


def _relatorio(p: Params, verifs: list[assembly.Verificacao],
               folgas: list[tuple[str, str, float]], calcos: int) -> str:
    total, (x, y, z), itens = assembly.massa_e_cg(p, calcos)
    g = wheel.verificar_oring(p)
    rpm = wheel.rpm_sob_carga(p)
    criterio_tensao = "limite médio do motor" if p.competicao else "vref"
    falhas = [v for v in verifs if not v.ok]
    faixa = [
        f"> **NÃO IMPRIMIR** — {len(falhas)} verificação(ões) falharam: "
        + ", ".join(v.nome for v in falhas) + ". As peças foram exportadas só para "
        "inspeção. Corrija o `medidas.toml` (ou o modelo) e rode o `build.py` de novo.",
        "",
    ] if falhas else []
    linhas = [
        "# Relatório de montagem — LFR ESP32-S3 competição" if p.competicao
        else "# Relatório de montagem — LFR v2",
        "",
    ] + faixa + [
        "Gerado por `hardware/cad/build.py`. Massas impressas estimadas (PETG "
        f"{p.petg_densidade * 1000:.2f} g/cm³, preenchimento {p.preenchimento:.0%}). "
        "Massas compradas estimadas até a pesagem, com referência em `specs.py` e no TOML.",
        "",
        "## Verificações",
        "",
        "| Verificação | Critério | Valor | Resultado |",
        "|-------------|----------|-------|-----------|",
    ] + [f"| {v.nome} | {v.criterio} | {v.valor} | {'✔' if v.ok else '✘'} |"
         for v in verifs] + [
        "",
        f"## Folgas por par (abaixo de {LIMITE_FOLGAS:.0f} mm)",
        "",
        "Distância mínima entre cada par de peças impressas, rodas e envelopes dos componentes. "
        "0,000 = contato de apoio ou encosto previsto (a interferência está nas verificações).",
        "",
        "| Peça A | Peça B | Folga (mm) |",
        "|--------|--------|------------|",
    ] + [f"| {a} | {b} | {d:.3f} |" for a, b, d in folgas] + [
        "",
        "## Números do modelo",
        "",
        "| Grandeza | Valor |",
        "|----------|-------|",
        f"| Massa total | {total:.0f} g |",
        f"| CG (x, y, z) | ({x:.1f}, {y:.1f}, {z:.1f}) mm — origem no eixo motriz, no chão |",
        f"| Carga nos patins | {x / p.lookahead:.1%} do peso (meta 10–20 %) |",
        f"| Lookahead (sensores → eixo) | {p.lookahead:.0f} mm |",
        f"| Roda (diâmetro com O-ring) | {p.roda_od:.1f} mm |",
        f"| O-ring | {g.id:.0f} × {g.cs:.1f} mm, fundo do canal ⌀{g.fundo_d:.2f} mm |",
        f"| Velocidade estimada | {wheel.velocidade_m_s(p.roda_od, rpm):.2f} m/s "
        f"(N20 {p.n20_rpm_6v:.0f} RPM @ 6 V, {criterio_tensao} {p.vref} V, "
        f"carga {wheel.CARGA:.0%}) |",
        f"| Aceleração a meia velocidade | {wheel.aceleracao_m_s2(p, total):.1f} m/s² |",
        f"| Folga mínima das rodas | {assembly.folga_minima_rodas(p, calcos):.2f} mm |",
        "| Envelope | {:.0f} × {:.0f} × {:.0f} mm |".format(*assembly.envelope(p, calcos)),
        "",
        "## Massas",
        "",
        "| Item | g |",
        "|------|---|",
    ] + [f"| {n} | {m:.1f} |" for n, m in itens] + [
        "",
        "## Peças para imprimir",
        "",
        "| Arquivo | Quantidade |",
        "|---------|------------|",
    ] + [f"| `{n}.stl` | {q} |" for n, q in (QUANTIDADE_COMPETICAO if p.competicao else QUANTIDADE).items()] + [
        "",
        "## Fixadores",
        "",
        "Comprimentos conferidos contra os furos do modelo (rosca útil ≥ "
        f"{fixadores.ENGATE_MIN:.0f} mm, ponta a ≥ {fixadores.FOLGA_PONTA} mm do fundo).",
        "",
        "| Qtd. | Item | Onde |",
        "|------|------|------|",
    ] + [f"| {q} | {item} | {onde} |" for q, item, onde in fixadores.lista(p)] + [
        "",
        "## Ligação do QTR-8A",
        "",
        "- Barra de pinos 8×2 ou 11×1 de 2,54 mm soldada **por cima** do QTR, que monta com "
        "a borda dos pinos para trás. O conector fêmea sai pela janela da viga da barra "
        f"(envelope de {components.CONECTOR_H:.1f} mm acima da placa, verificado contra "
        "interferência).",
        f"- Chicote de 11 fios AWG 30 (⌀ ≤ 0,6 mm, uma camada): volta por cima da língua, "
        "desce pelo rasgo na ponta de trás da língua (e do calço da língua), corre no canal "
        f"de {chicote.LARGURA:.0f} × {chicote.CANAL_PROF:.1f} mm no topo da base, por baixo "
        "do suporte 2×18650 e das paredes do berço, e sobe entre os conectores dos N20 até o "
        "perfboard.",
    ]
    if p.competicao:
        linhas.extend(["", *_relatorio_competicao(p, calcos)])
    return "\n".join(linhas) + "\n"


def _projecoes(montagem: Compound, destino: Path) -> None:
    for nome, origem, cima in (
        ("superior", (0, 0, 500), (1, 0, 0)),
        ("lateral", (0, -500, 0), (0, 0, 1)),
    ):
        arestas, _ = montagem.project_to_viewport(origem, cima, look_at=(0, 0, 0))
        desenho = ExportSVG(margin=4, line_weight=0.25)
        desenho.add_shape(arestas)
        desenho.write(str(destino / f"montagem_{nome}.svg"))


def executar(destino: Path, p: Params | None = None, calcos: int = 0
             ) -> tuple[dict[str, Path], list[assembly.Verificacao]]:
    """Exporta tudo para `destino` e devolve (STLs gerados, verificações)."""
    p = p or carregar()
    destino.mkdir(parents=True, exist_ok=True)
    saidas = {}
    for nome, (montagem, mesa) in _pecas(p, calcos).items():
        export_stl(mesa, str(destino / f"{nome}.stl"))
        export_step(montagem, str(destino / f"{nome}.step"))
        saidas[nome] = destino / f"{nome}.stl"
    tudo = {**assembly.pecas_impressas(p, calcos), **assembly.rodas(p),
            **assembly.componentes(p, calcos)}
    pecas_montadas = []
    for nome, solido in tudo.items():
        peca = copy(solido) if p.competicao else solido
        if p.competicao:
            peca.label = nome
        pecas_montadas.append(peca)
    montagem = Compound(children=pecas_montadas)
    export_step(montagem, str(destino / "assembly.step"))
    if p.competicao:
        _projecoes(montagem, destino)
    verifs = assembly.verificacoes(p, calcos)
    folgas = assembly.folgas_por_par(p, LIMITE_FOLGAS, calcos)
    (destino / "relatorio_montagem.md").write_text(_relatorio(p, verifs, folgas, calcos),
                                                   encoding="utf-8")
    return saidas, verifs


def gerar(destino: Path, p: Params | None = None) -> dict[str, Path]:
    return executar(destino, p)[0]


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--perfil", choices=("v2", "competicao"), default="v2",
                    help="montagem central v2 ou ESP32-S3 com ajuste do QTR")
    ap.add_argument("--calcos", type=int, choices=range(fixadores.MAX_CALCOS + 1), default=0,
                    help="calços de 0,5 mm por apoio e sob a língua da barra")
    ap.add_argument("--medidas", type=Path, default=None,
                    help="TOML de medidas (padrão: hardware/cad/medidas.toml)")
    ap.add_argument("--saida", type=Path,
                    help="pasta de saída (padrão: out/ ou out/competicao/ conforme o perfil)")
    args = ap.parse_args(argv)
    try:
        p = carregar(args.medidas, perfil=args.perfil)
        if p.competicao and p.sensor_altura + args.calcos * components.CALCO_T > (
                FAIXAS_COMPETICAO["sensor_altura"][1]):
            raise ValueError("a altura óptica com calços ultrapassa 6 mm")
    except (KeyError, ValueError, OSError) as erro:
        print(f"ERRO no medidas.toml: {erro}", file=sys.stderr)
        return 2
    saida_padrao = CAD_DIR / "out"
    saida = args.saida or (saida_padrao / "competicao" if p.competicao else saida_padrao)
    _, verifs = executar(saida, p, args.calcos)
    print((saida / "relatorio_montagem.md").read_text(encoding="utf-8"))
    falhas = [v for v in verifs if not v.ok]
    if falhas:
        print("NÃO IMPRIMIR: " + "; ".join(f"{v.nome} ({v.valor})" for v in falhas),
              file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
