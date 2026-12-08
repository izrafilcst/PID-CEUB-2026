import contextlib
import io
import sys
import tempfile
import unittest
from dataclasses import replace
from pathlib import Path

from build123d import import_step

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import assembly
import build
from params import carregar
from printability import area_balanco
from parts import base, components, electronics, sensor_bar, skid
from parts.common import na_mesa
from test_build import malha_stl


class TestCompeticao(unittest.TestCase):
    def setUp(self):
        self.p = carregar(perfil="competicao")

    def test_qtr_inteiro_a_direita(self):
        central = carregar()
        qtr = components.qtr(self.p).bounding_box()
        self.assertAlmostEqual((qtr.min.Y + qtr.max.Y) / 2, -25.0)
        self.assertAlmostEqual(qtr.size.Y, components.qtr(central).bounding_box().size.Y)
        self.assertAlmostEqual(qtr.min.Z, 3.0)
        for (_, central_y), (_, competicao_y) in zip(
                sensor_bar.furos_qtr(central), sensor_bar.furos_qtr(self.p)):
            self.assertAlmostEqual(competicao_y - central_y, -25.0)
        conector = components.conector_qtr(self.p).bounding_box()
        conector_central = components.conector_qtr(central).bounding_box()
        self.assertAlmostEqual(conector.min.Y - conector_central.min.Y, -25.0)
        barra = sensor_bar.fazer(self.p)
        self.assertAlmostEqual(barra.distance_to(components.qtr(self.p)), 0.0)
        self.assertGreaterEqual(barra.distance_to(components.conector_qtr(self.p)), 0.49)

    def test_apoios_simetricos_permanecem_com_o_ajuste_lateral(self):
        apoios = [skid.fazer(self.p, lado).bounding_box().center()
                  for lado in (-1, 1)]
        self.assertAlmostEqual(apoios[0].Y, -apoios[1].Y)
        for offset in (-30.0, 0.0):
            p = replace(self.p, qtr_offset_y=offset)
            for lado, apoio in zip((-1, 1), apoios):
                self.assertEqual(skid.fazer(p, lado).bounding_box().center(), apoio)

    def test_montagem_sem_colisoes_nos_extremos(self):
        for offset in (-30.0, 0.0):
            for avancamento in (80.0, 95.0):
                p = replace(self.p, qtr_offset_y=offset, lookahead=avancamento)
                for calcos in (0, 6):
                    with self.subTest(offset=offset, avancamento=avancamento, calcos=calcos):
                        self.assertEqual(assembly.interferencias(p, calcos), [])
                        self.assertGreaterEqual(assembly.folga_minima_rodas(p, calcos), 0.5)
                        self.assertTrue(all(a <= b for a, b in zip(
                            assembly.envelope(p, calcos), assembly.ENVELOPE_MAX)))
                        self.assertAlmostEqual(
                            assembly.componentes(p, calcos)["QTR-8A"].bounding_box().min.Z,
                            3.0 + 0.5 * calcos)
                        self.assertAlmostEqual(
                            assembly.pecas_impressas(p, calcos)["patim D"].bounding_box().min.Z,
                            0.0)

    def test_altura_reimpressa_mantem_barra_apoiada_na_base(self):
        p = replace(self.p, sensor_altura=6.0)
        self.assertAlmostEqual(components.qtr(p).bounding_box().min.Z, 6.0)
        self.assertAlmostEqual(sensor_bar.fazer(p).distance_to(base.fazer(p)), 0.0)
        self.assertEqual(assembly.interferencias(p), [])

    def test_ajuste_avanco_reutiliza_base(self):
        inicio = replace(self.p, lookahead=80.0)
        fim = replace(self.p, lookahead=95.0)
        self.assertEqual(sensor_bar.furos_base(inicio), sensor_bar.furos_base(fim))
        self.assertAlmostEqual(base.fazer(inicio).volume, base.fazer(fim).volume, places=5)

    def test_chicote_continuo_da_janela_ao_perfboard(self):
        componentes = assembly.componentes(self.p)
        conector = componentes["conector do QTR-8A"]
        chicote = componentes["chicote do QTR-8A"]
        self.assertEqual(len(chicote.solids()), 1)
        self.assertAlmostEqual(chicote.distance_to(conector), 0.0, places=5)
        self.assertAlmostEqual(chicote.bounding_box().min.Z, 6.3)
        self.assertAlmostEqual(chicote.distance_to(componentes["perfboard"]), 0.0, places=5)

    def test_usb_e_headers_tem_acesso_com_suporte_montado(self):
        solidos = {**assembly.pecas_impressas(self.p), **assembly.rodas(self.p),
                   **assembly.componentes(self.p)}
        devkit = solidos.pop("DevKitC-1").bounding_box()
        perfboard = solidos["perfboard"].bounding_box()
        self.assertAlmostEqual(devkit.size.X, 62.74)
        self.assertAlmostEqual(devkit.size.Y, 25.40)
        self.assertGreater(devkit.min.Z, perfboard.max.Z)
        zonas = electronics.acessos(self.p)
        self.assertEqual(set(zonas), {"USB/UART", "USB nativa", "headers J1/J3", "chave"})
        for nome, zona in zonas.items():
            for peca, solido in solidos.items():
                self.assertLessEqual((zona & solido).volume, 1e-3, (nome, peca))

    def test_perfil_rejeita_intervalo_invalido_e_mantem_legado_central(self):
        self.assertEqual(carregar().qtr_offset_y, 0.0)
        with tempfile.TemporaryDirectory() as tmp:
            medidas = Path(tmp) / "medidas.toml"
            for ajuste in ("qtr_offset_y = -30.1", "qtr_offset_y = 1.0",
                           "lookahead = 79.9", "sensor_altura = 6.1"):
                with self.subTest(ajuste=ajuste):
                    medidas.write_text("[medidas]\n" + ajuste + "\n")
                    with self.assertRaises(ValueError):
                        carregar(medidas, perfil="competicao")
            medidas.write_text("[medidas]\nqtr_offset_y = 0.0\n")
            self.assertEqual(carregar(medidas, perfil="competicao").qtr_offset_y, 0.0)

    def test_suporte_devkit_impresso_com_a_face_adesiva_na_mesa(self):
        peca = na_mesa(electronics.suporte_devkit(self.p), electronics.ROT_IMPRESSAO_DEVKIT)
        self.assertLessEqual(area_balanco(peca), 0.01)
        self.assertLessEqual(max(peca.bounding_box().size.X, peca.bounding_box().size.Y),
                             self.p.mesa)

    def test_export_do_perfil_contem_suporte_e_montagem_validos(self):
        with tempfile.TemporaryDirectory() as tmp:
            destino = Path(tmp) / "out"
            with contextlib.redirect_stdout(io.StringIO()), \
                    contextlib.redirect_stderr(io.StringIO()) as err:
                codigo = build.main(["--perfil", "competicao", "--saida", str(destino)])
            self.assertEqual(codigo, 0, err.getvalue())
            for arquivo in destino.glob("*.stl"):
                self.assertEqual(malha_stl(arquivo)[:3], (0, 0, 1), arquivo.name)
            for nome in ("barra_sensores", "suporte_devkitc"):
                self.assertTrue((destino / f"{nome}.stl").is_file())
                peca = import_step(destino / f"{nome}.step")
                self.assertEqual(len(peca.solids()), 1)
                self.assertTrue(peca.is_valid)
            self.assertGreater(len(import_step(destino / "assembly.step").solids()), 12)
            for vista in ("superior", "lateral"):
                self.assertIn("<svg ", (destino / f"montagem_{vista}.svg").read_text())
