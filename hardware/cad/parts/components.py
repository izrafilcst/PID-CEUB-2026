"""Envelopes das peças compradas, na posição de montagem (spec §5.2, §5.4)."""
from __future__ import annotations

from build123d import Part

from params import Params, altura_eixo
from parts import electronics
from parts.common import caixa, caixa_lim, cil_z

CALCO_T = 0.5  # mm por calço sob o patim


def motor(p: Params, lado: int) -> Part:
    """Corpo do N20 + conector traseiro. lado = +1 (esquerdo, y > 0) ou -1 (direito)."""
    zc = altura_eixo(p)
    y_face = lado * p.motor_face_y
    y_fundo = y_face - lado * p.n20_total_l
    y_conector = y_fundo - lado * p.n20_conector_l
    corpo = caixa_lim(-p.n20_largura / 2, p.n20_largura / 2, min(y_face, y_fundo),
                      max(y_face, y_fundo), zc - p.n20_altura / 2, zc + p.n20_altura / 2)
    conector = caixa_lim(-4.8, 4.8, min(y_fundo, y_conector), max(y_fundo, y_conector),
                         zc - 2.0, zc + 2.0)
    return corpo + conector


def suporte_bateria(p: Params) -> Part:
    x0 = p.suporte_x_traseira
    return caixa_lim(x0, x0 + p.suporte_w, -p.suporte_l / 2, p.suporte_l / 2,
                     p.base_topo, p.base_topo + p.suporte_h)


def qtr(p: Params, calcos: int = 0) -> Part:
    z0 = p.sensor_altura + calcos * CALCO_T
    return caixa(p.qtr_w, p.qtr_l, p.qtr_t, x=p.lookahead, y=p.qtr_offset_y, z=z0)


PASSO_PINOS = 2.54
CONECTOR_H = 16.5   # barra de pinos (2,5 mm de plástico) + conector fêmea tipo Dupont (14 mm)


def campo_pinos_qtr(p: Params, calcos: int = 0) -> tuple[float, float, float, float, float]:
    """(x0, x1, y0, y1, z0) do campo de pinos do QTR-8A (2 fileiras), na montagem.

    O QTR monta com os componentes para cima e a borda dos pinos para trás (−X); a ponta
    com o furo intermediário fica do lado +Y.
    """
    x_borda = p.lookahead - p.qtr_w / 2
    x0 = x_borda + p.qtr_pinos_borda - PASSO_PINOS / 2
    x1 = x_borda + p.qtr_pinos_borda + PASSO_PINOS + PASSO_PINOS / 2
    y1 = p.qtr_offset_y + p.qtr_l / 2 - p.qtr_pinos_ini
    y0 = p.qtr_offset_y + p.qtr_l / 2 - p.qtr_pinos_fim
    z0 = p.sensor_altura + calcos * CALCO_T + p.qtr_t
    return x0, x1, y0, y1, z0


def conector_qtr(p: Params, calcos: int = 0) -> Part:
    """Barra de pinos soldada por cima do QTR + conector fêmea: sai pela janela da barra."""
    x0, x1, y0, y1, z0 = campo_pinos_qtr(p, calcos)
    return caixa_lim(x0, x1, y0, y1, z0, z0 + CONECTOR_H)


def perfboard(p: Params) -> Part:
    """Perfboard + volume dos componentes por cima + 2 mm de terminais por baixo."""
    x1 = p.perf_x_frente
    x0 = x1 - p.perf_l
    placa = caixa_lim(x0, x1, -p.perf_w / 2, p.perf_w / 2, p.perf_z, p.perf_z + p.perf_t)
    if p.competicao:
        for x, y in electronics.furos_suporte_devkit(p):
            placa -= cil_z(p.tol.furo_m3, p.perf_t + 2, x, y, p.perf_z - 1)
    cima = caixa_lim(x0 + 2, x1 - 2, -p.perf_w / 2 + 2, p.perf_w / 2 - 2,
                     p.perf_z + p.perf_t, p.perf_z + p.perf_t + p.eletronica_h)
    baixo = caixa_lim(x0 + 8, x1 - 8, -p.perf_w / 2 + 8, p.perf_w / 2 - 8,
                      p.perf_z - 2.0, p.perf_z)   # terminais longe das colunas de fixação
    if p.competicao:
        cima -= electronics.reserva_suporte_devkit(p)
        baixo -= electronics.reserva_suporte_devkit(p)
    return placa + cima + baixo


def massas(p: Params, calcos: int = 0) -> list[tuple[str, float, Part]]:
    """Peças compradas com massa e sólido de referência (centro de massa = centróide)."""
    zc = altura_eixo(p)
    perifericos = [
        ("N20 esquerdo", p.n20_massa, motor(p, +1)),
        ("N20 direito", p.n20_massa, motor(p, -1)),
        ("2 células 18650", 2 * p.celula_massa, suporte_bateria(p)),
        ("Suporte 2×18650", p.suporte_massa, suporte_bateria(p)),
        ("QTR-8A", p.qtr_massa, qtr(p, calcos)),
        ("Eletrônica no perfboard", p.eletronica_massa, perfboard(p)),
        ("Fios e parafusos", p.fios_parafusos_massa, perfboard(p)),
        ("O-rings", 2 * p.oring_massa, cil_z(1, 1, 0, 0, zc)),
    ]
    if p.competicao:
        perifericos.append(("ESP32-S3 DevKitC-1 (estimado)", p.devkit_massa, electronics.devkit(p)))
    return perifericos
