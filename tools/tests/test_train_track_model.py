import csv
import math
from pathlib import Path
import random
import shutil
import subprocess
import sys
import tempfile
import unittest

try:
    from tools import train_track_model as track
except ModuleNotFoundError:
    import train_track_model as track


ROOT = Path(__file__).resolve().parents[2]
FIELDS = ["session", "label", *(f"s{i}" for i in range(8)),
          "rpmL", "rpmR", "errorTenthsMm", "confidencePct"]


def sample(session="run1", label="straight", **changes):
    row = dict.fromkeys(FIELDS, 0)
    row.update(session=session, label=label, s3=900, s4=1000,
               rpmL=700, rpmR=700, confidencePct=95)
    row.update(changes)
    return row


class TrackTrainerTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.directory = Path(directory.name)
        self.csv_path = self.directory / "capture.csv"

    def write_csv(self, rows):
        with self.csv_path.open("w", newline="", encoding="utf-8") as handle:
            writer = csv.DictWriter(handle, fieldnames=FIELDS)
            writer.writeheader()
            writer.writerows(rows)

    def test_windows_use_only_the_current_and_previous_sample_in_one_session(self):
        self.write_csv([
            sample("run1", s1=100, rpmL=-4000, rpmR=4000, errorTenthsMm=-1200),
            sample("run2", s1=800),
            sample("run1", "tight", s1=300, rpmL=-200, rpmR=400,
                   errorTenthsMm=50, confidencePct=13),
            sample("run2", "3", s1=700),
        ])
        sessions = track.read_sessions(self.csv_path)
        run1, = sessions["run1"]
        run2, = sessions["run2"]
        self.assertEqual(run1.label, 2)
        self.assertEqual(run1.features[:12],
                         (0, .3, 0, .9, 1, 0, 0, 0, -.1, .2, .05, .13))
        self.assertEqual(run1.features[12:],
                         (0, .1, 0, .9, 1, 0, 0, 0, -1, 1, -1, .95))
        self.assertEqual(run2.label, 3)
        self.assertEqual(run2.features[13], .8)

    def test_invalid_required_values_are_rejected_even_in_first_sample(self):
        for field, value in (("session", " "), ("label", "curve"), ("s7", 1001),
                             ("s0", -1), ("rpmL", -32769), ("rpmR", 32768),
                             ("errorTenthsMm", "NaN"), ("errorTenthsMm", -32769),
                             ("confidencePct", 101), ("confidencePct", "4.5")):
            with self.subTest(field=field, value=value):
                self.write_csv([sample(**{field: value}), sample()])
                with self.assertRaisesRegex(ValueError, field):
                    track.read_sessions(self.csv_path)

    def test_missing_duplicate_or_truncated_csv_columns_are_rejected(self):
        for raw in ("session,label\nrun1,straight\n",
                    ",".join([*FIELDS, "s0"]) + "\n",
                    ",".join(FIELDS) + "\nrun1,straight,0\n"):
            with self.subTest(raw=raw):
                self.csv_path.write_text(raw, encoding="utf-8")
                with self.assertRaises(ValueError):
                    track.read_sessions(self.csv_path)

    def test_split_keeps_whole_sessions_and_is_reproducible(self):
        sessions = {f"run{i}": [track.Window((i,)*24, label) for label in range(4)]
                    for i in range(5)}
        train, validation = track.split_sessions(sessions, seed=42)
        self.assertEqual((train, validation), track.split_sessions(sessions, seed=42))
        self.assertTrue(set(train).isdisjoint(validation))
        self.assertEqual(set(train) | set(validation), sessions.keys())
        self.assertEqual(track.split_sessions(sessions, seed=42, validation=["run1"])[1],
                         ["run1"])
        with self.assertRaisesRegex(ValueError, "sess"):
            track.split_sessions({"run1": sessions["run1"]}, seed=42)
        with self.assertRaisesRegex(ValueError, "tight"):
            track.split_sessions({**sessions, "no-tight": sessions["run0"][:2]},
                                 seed=42, validation=["no-tight"])

    def test_metrics_identify_tight_as_straight_and_track_support(self):
        report = track.metrics([0, 1, 2, 2, 2, 3], [0, 1, 2, 0, 1, 3])
        self.assertEqual(report["tight_recall"], 1/3)
        self.assertEqual(report["tight_as_straight"], 1)
        self.assertEqual(report["tight_count"], 3)

    def test_cli_compares_all_models_and_exports_deterministically(self):
        cases = [
            ("straight", {"s3": 900, "s4": 900}),
            ("wide", {"s3": 700, "s4": 300, "rpmR": 540, "errorTenthsMm": 250}),
            ("tight", {"s3": 0, "s4": 0, "s6": 1000, "s7": 1000,
                       "rpmR": 100, "errorTenthsMm": 500}),
            ("crossing", {f"s{i}": 1000 for i in range(8)}),
        ]
        self.write_csv([sample(session, label, **values)
                        for session in ("morning", "afternoon", "evening")
                        for label, values in cases for _ in range(40)])
        header = self.directory / "TrackWeights.h"
        command = [sys.executable, str(ROOT / "tools/train_track_model.py"),
                   str(self.csv_path), "--validation-session", "evening",
                   "--seed", "123", "--export", str(header)]
        result = subprocess.run(command, check=True, capture_output=True, text=True)
        for name in ("regra", "arvore", "MLP"):
            self.assertIn(name, result.stdout)
        self.assertIn("tight recall", result.stdout)
        self.assertIn("tight -> straight", result.stdout)
        first_header = header.read_bytes()
        repeated = subprocess.run(command, check=True, capture_output=True, text=True)
        self.assertEqual(result.stdout, repeated.stdout)
        self.assertEqual(first_header, header.read_bytes())
        self.assertRegex(result.stdout, r"MLP.*tight recall (?:0\.9[0-9]+|1\.0+)")

    @unittest.skipUnless(shutil.which("g++"), "g++ necessário para testar paridade")
    def test_exported_network_matches_python_predictions_in_cpp(self):
        rng = random.Random(42)
        def weights(rows, cols):
            return [[rng.uniform(-1, 1) for _ in range(cols)] for _ in range(rows)]

        model = track.MLP(weights(8, 24), weights(1, 8)[0],
                          weights(4, 8), weights(1, 4)[0])
        include = self.directory / "config"
        include.mkdir()
        track.export_weights(model, include / "TrackWeights.h")
        frames = [[*(rng.randint(0, 1000) for _ in range(8)),
                   rng.randint(-4000, 4000), rng.randint(-4000, 4000),
                   rng.randint(-2000, 2000), rng.randint(0, 100)] for _ in range(30)]
        program = self.directory / "parity.cpp"
        frame_literals = ",\n".join("{{" + ", ".join(map(str, row[:8])) + "}, "
                                     + ", ".join(map(str, row[8:])) + "}" for row in frames)
        program.write_text(
            '#include "strategy/TrackModel.h"\n#include <cstdio>\n'
            'int main() {\n TrackModel model;\n'
            ' const struct { uint16_t s[8]; int16_t left, right, error; uint8_t confidence; }'
            ' frames[] = {\n' + frame_literals + '\n};\n'
            ' for (const auto& f : frames) {\n'
            '   auto p = model.update(f.s, f.left, f.right, f.error, f.confidence);\n'
            '   std::printf("%u %u\\n", unsigned(p.label), unsigned(p.confidencePct));\n'
            ' }\n model.reset();\n const auto& f = frames[0];\n'
            ' auto p = model.update(f.s, f.left, f.right, f.error, f.confidence);\n'
            ' std::printf("%u %u\\n", unsigned(p.label), unsigned(p.confidencePct));\n}\n',
            encoding="utf-8",
        )
        binary = self.directory / "parity"
        subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                        "-I", str(self.directory), "-I", str(ROOT / "src"),
                        str(program), str(ROOT / "src/strategy/TrackModel.cpp"),
                        "-o", str(binary)], check=True, capture_output=True, text=True)
        result = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
        predictions = [tuple(map(int, line.split())) for line in result.stdout.splitlines()]
        self.assertEqual(predictions[0], (255, 0))
        self.assertEqual(predictions[-1], (255, 0))
        for idx, (previous, current) in enumerate(zip(frames, frames[1:]), start=1):
            label, confidence = model.predict(track.normalize(current) + track.normalize(previous))
            with self.subTest(sample=idx):
                self.assertEqual(predictions[idx], (label, math.floor(confidence * 100 + .5)))


if __name__ == "__main__":
    unittest.main()
