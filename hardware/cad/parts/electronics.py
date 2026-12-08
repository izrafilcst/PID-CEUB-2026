"""Suportes da eletrônica (spec §5.4): colunas do perfboard com insertos M3, suporte da chave
liga/desliga na lateral e rasgos para abraçadeira do porta-fusível."""
from __future__ import annotations

from build123d import Part, Pos, Rectangle, Rot, loft

from params import Params
from parts.common import caixa, caixa_lim, cil_z

COLUNA_D = 7.0


def furos_perfboard(p: Params) -> list[tuple[float, float]]:
    x1 = p.perf_x_frente - p.perf_furo_canto
    x0 = p.perf_x_frente - p.perf_l + p.perf_furo_canto
    y = p.perf_w / 2 - p.perf_furo_canto
    return [(x0, -y), (x0, y), (x1, -y), (x1, y)]


def colunas(p: Params) -> Part:
    h = p.perf_z - p.base_topo
    peca = None
    for x, y in furos_perfboard(p):
        c = cil_z(COLUNA_D, h, x, y, p.base_topo) - \
            cil_z(p.tol.inserto_m3_d, p.tol.inserto_m3_prof, x, y,
                  p.perf_z - p.tol.inserto_m3_prof)
        peca = c if peca is None else peca + c
    return peca


def suporte_chave(p: Params) -> Part:
    """Aba vertical na lateral esquerda, atrás do eixo, com janela para a chave deslizante."""
    x = p.perf_x_frente - p.perf_l / 2
    y0 = p.base_meia_largura - p.parede
    aba = caixa_lim(x - 10, x + 10, y0, p.base_meia_largura, p.base_topo, p.base_topo + 14)
    j = p.tol.deslizante / 2
    janela = caixa_lim(x - p.interruptor_l / 2 - j, x + p.interruptor_l / 2 + j, y0 - 1,
                       p.base_meia_largura + 1, p.base_topo + 6 - p.interruptor_h / 2 - j,
                       p.base_topo + 6 + p.interruptor_h / 2 + j)
    return aba - janela


REBAIXO_ABRACADEIRA = 1.6   # canal sob a placa entre os rasgos (abraçadeira ≤ 1,2 mm)
ABRACADEIRA_T = 1.2
ABRACADEIRA_W = 2.5


def _centro_rasgos(p: Params) -> tuple[float, float]:
    return p.perf_x_frente - p.perf_l / 2, -(p.base_meia_largura - 8)


def rasgos_abracadeira(p: Params) -> Part:
    """Dois rasgos 3,5 × 1,5 passantes para prender o porta-fusível com abraçadeira, ligados
    por um rebaixo na face de baixo: o trecho da abraçadeira que passa por baixo da placa
    fica dentro da placa, sem invadir o vão livre (A-WP2-04)."""
    x, y = _centro_rasgos(p)
    rasgos = (caixa_lim(x - 9, x - 7.5, y - 1.75, y + 1.75, p.base_z - 1, p.base_topo + 1) +
              caixa_lim(x + 7.5, x + 9, y - 1.75, y + 1.75, p.base_z - 1, p.base_topo + 1))
    rebaixo = caixa_lim(x - 9, x + 9, y - 1.75, y + 1.75, p.base_z - 1,
                        p.base_z + REBAIXO_ABRACADEIRA)
    return rasgos + rebaixo


def abracadeira_porta_fusivel(p: Params) -> Part:
    """Envelope do trecho da abraçadeira sob a placa, puxado contra o teto do rebaixo."""
    x, y = _centro_rasgos(p)
    z1 = p.base_z + REBAIXO_ABRACADEIRA
    return caixa_lim(x - 8.25, x + 8.25, y - ABRACADEIRA_W / 2, y + ABRACADEIRA_W / 2,
                     z1 - ABRACADEIRA_T, z1)


# Berço do DevKit sobre o perfboard. O centro fica livre das duas fileiras de headers.
DEVKIT_PE_X = 23.0
DEVKIT_PE_Y = 12.0
DEVKIT_FUROS_DX = 16.0
DEVKIT_TORRE_X = 9.0
ROT_IMPRESSAO_DEVKIT = Rot(180, 0, 0)  # face adesiva na mesa, furos dos insertos voltados para cima
DEVKIT_FOLGA_VERTICAL = 1.5     # entre os chicotes de headers e os periféricos
CHAVE_CURSO_LATERAL = 15.0


def _centro_perfboard(p: Params) -> float:
    return p.perf_x_frente - p.perf_l / 2


def _pcb_devkit(p: Params) -> tuple[float, float, float]:
    x_frente = p.perf_x_frente - 6.0
    z_inferior = (p.perf_z + p.perf_t + p.eletronica_h
                  + DEVKIT_FOLGA_VERTICAL + p.devkit_headers_h)
    return x_frente - p.devkit_l, x_frente, z_inferior


def furos_suporte_devkit(p: Params) -> list[tuple[float, float]]:
    x = _centro_perfboard(p)
    return [(x - DEVKIT_FUROS_DX / 2, 0.0), (x + DEVKIT_FUROS_DX / 2, 0.0)]


def reserva_suporte_devkit(p: Params) -> Part:
    """Volume a manter livre de periféricos e terminais sobre e sob o perfboard."""
    return caixa(DEVKIT_PE_X + 1.0, DEVKIT_PE_Y + 1.0, p.eletronica_h + p.perf_t + 4.0,
                 _centro_perfboard(p), 0, p.perf_z - 3.0)


def suporte_devkit(p: Params) -> Part:
    """Pé com dois insertos M3 por baixo e topo para a fita isolante de montagem."""
    _, _, z_pcb = _pcb_devkit(p)
    x = _centro_perfboard(p)
    z0 = p.perf_z + p.perf_t
    z1 = z_pcb - p.devkit_fita_t
    h_pe = p.tol.inserto_m3_prof + 1.5
    pe = caixa(DEVKIT_PE_X, DEVKIT_PE_Y, h_pe, x, 0, z0)
    # Transição de 45° para imprimir sem suporte com a face adesiva na mesa.
    z_pe = z0 + h_pe
    z_torre = z_pe + (DEVKIT_PE_X - DEVKIT_TORRE_X) / 2
    ombros = loft([
        Pos(x, 0, z_pe) * Rectangle(DEVKIT_PE_X, DEVKIT_PE_Y),
        Pos(x, 0, z_torre) * Rectangle(DEVKIT_TORRE_X, DEVKIT_PE_Y),
    ], ruled=True)
    torre = caixa(DEVKIT_TORRE_X, DEVKIT_PE_Y, z1 - z_torre, x, 0, z_torre)
    mesa = caixa(28.0, DEVKIT_PE_Y, 3.0, x, 0, z1 - 3.0)
    suporte = pe + ombros + torre + mesa
    for fx, fy in furos_suporte_devkit(p):
        suporte -= cil_z(p.tol.inserto_m3_d, p.tol.inserto_m3_prof, fx, fy, z0)
    return suporte


def devkit(p: Params) -> Part:
    """Envelope do PCB povoado, com USBs na ponta traseira do carro."""
    x0, x1, z0 = _pcb_devkit(p)
    h = p.devkit_pcb_t + p.devkit_altura_topo
    return caixa_lim(x0, x1, -p.devkit_w / 2, p.devkit_w / 2, z0, z0 + h)


def antena_devkit(p: Params) -> Part:
    """Projeção externa aproximada da antena do módulo, à frente do PCB."""
    _, x, z = _pcb_devkit(p)
    return caixa(p.devkit_antena_l, p.devkit_antena_w, p.devkit_altura_topo,
                 x + p.devkit_antena_l / 2, 0.0, z + p.devkit_pcb_t)


def fita_devkit(p: Params) -> Part:
    """Espaçador adesivo isolante no centro do PCB, sem contato com os headers."""
    _, _, z = _pcb_devkit(p)
    return caixa(24.0, 10.0, p.devkit_fita_t, _centro_perfboard(p), 0.0, z - p.devkit_fita_t)


def acessos(p: Params) -> dict[str, Part]:
    """Volumes livres para inserir cabos e operar a chave da montagem de competição."""
    x0, _, z0 = _pcb_devkit(p)
    comprimento = p.devkit_usb_plug_l
    altura_plugue = p.devkit_usb_plug_h
    z_usb = z0 + p.devkit_pcb_t + p.devkit_usb_z - altura_plugue / 2
    usb = {
        nome: caixa(comprimento, p.devkit_usb_plug_w, altura_plugue,
                    x0 - comprimento / 2, lado * p.devkit_usb_dist / 2, z_usb)
        for nome, lado in (("USB/UART", +1), ("USB nativa", -1))
    }
    # A dimensão de 8 mm começa no centro do primeiro pino (passo de 2,54 mm).
    header_x = x0 + p.devkit_headers_x_usb - 1.27 + p.devkit_headers_comp / 2
    headers = [
        caixa(p.devkit_headers_comp, p.devkit_headers_plug_w, p.devkit_headers_h,
              header_x, lado * p.devkit_headers_dist / 2, z0 - p.devkit_headers_h)
        for lado in (-1, +1)
    ]
    x_chave = _centro_perfboard(p)
    y_chave = p.base_meia_largura + CHAVE_CURSO_LATERAL / 2
    chave = caixa(p.interruptor_l, CHAVE_CURSO_LATERAL, p.interruptor_h,
                  x_chave, y_chave, p.base_topo + 6 - p.interruptor_h / 2)
    return {**usb, "headers J1/J3": headers[0] + headers[1], "chave": chave}
