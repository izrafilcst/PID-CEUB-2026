import csv
import io
import tempfile
import unittest
from pathlib import Path

try:
    from tools.track_acceptance import analyze_csv, write_report
except ModuleNotFoundError:
    # `unittest discover -s tests` runs with tools/ as the import root.
    from track_acceptance import analyze_csv, write_report


FIELDS = [
    "session", "configuration", "attempt", "elapsed_s", "left_track",
    "autonomous_stop", "stop_on_line", "stop_within_zone", "stop_hold_s", "evidence",
]


def row(session="s1", configuration="fast", attempt=1, *, valid=True, elapsed="10.0"):
    return {
        "session": session,
        "configuration": configuration,
        "attempt": str(attempt),
        "elapsed_s": elapsed,
        "left_track": "false" if valid else "true",
        "autonomous_stop": "true" if valid else "false",
        "stop_on_line": "true" if valid else "false",
        "stop_within_zone": "true" if valid else "false",
        "stop_hold_s": "2.0" if valid else "0.0",
        "evidence": "video/run.mp4" if valid else "",
    }


class TrackAcceptanceTests(unittest.TestCase):
    def analyze_rows(self, rows):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "runs.csv"
            with path.open("w", newline="", encoding="utf-8") as handle:
                writer = csv.DictWriter(handle, fieldnames=FIELDS)
                writer.writeheader()
                writer.writerows(rows)
            return analyze_csv(path)

    def test_invalid_attempt_breaks_only_its_configuration_streak(self):
        rows = [row(attempt=1), row(attempt=2), row(attempt=3, valid=False)]
        rows += [row(attempt=i) for i in range(4, 8)]
        rows += [row(session="s2", configuration="slow", attempt=i) for i in range(1, 5)]
        result = self.analyze_rows(rows)
        self.assertEqual(result["configurations"]["fast"]["max_streak"], 4)
        self.assertEqual(result["configurations"]["slow"]["max_streak"], 4)
        self.assertFalse(result["configurations"]["fast"]["eligible"])

    def test_thirty_consecutive_valid_attempts_qualify_and_report_metrics(self):
        rows = [row(attempt=i, elapsed=str(40 - i)) for i in range(1, 31)]
        result = self.analyze_rows(rows)
        config = result["configurations"]["fast"]
        self.assertTrue(config["eligible"])
        self.assertEqual(config["max_streak"], 30)
        self.assertEqual(config["valid_rate"], 1.0)
        self.assertEqual(config["best_time_s"], 10.0)
        self.assertEqual(config["median_time_s"], 24.5)
        self.assertEqual(result["fastest_eligible"], "fast")

    def test_header_only_is_not_success(self):
        result = self.analyze_rows([])
        self.assertEqual(result["configurations"], {})
        self.assertIsNone(result["fastest_eligible"])
        output = io.StringIO()
        write_report(result, output)
        self.assertIn("nenhuma configuração elegível", output.getvalue())

    def test_fastest_eligible_uses_best_lap_even_when_the_median_is_slower(self):
        rows = [row(configuration="a", attempt=i, elapsed="9" if i == 1 else "12")
                for i in range(1, 31)]
        rows += [row(session="s2", configuration="b", attempt=i, elapsed="10")
                 for i in range(1, 31)]
        self.assertEqual(self.analyze_rows(rows)["fastest_eligible"], "a")

    def test_malformed_boolean_nonfinite_number_and_attempt_order_are_rejected(self):
        for changes in (
            {"left_track": "yes"},
            {"elapsed_s": "nan"},
        ):
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                self.analyze_rows([dict(row(), **changes)])
        with self.assertRaises(ValueError):
            self.analyze_rows([row(attempt=2), row(attempt=1)])

    def test_missing_measurements_are_invalid_and_reset_streak(self):
        missing = row(attempt=2, valid=False)
        missing["elapsed_s"] = ""
        result = self.analyze_rows([row(attempt=1), missing, row(attempt=3)])
        config = result["configurations"]["fast"]
        self.assertEqual(config["attempts"], 3)
        self.assertEqual(config["valid_count"], 2)
        self.assertEqual(config["max_streak"], 1)
        self.assertEqual(config["best_time_s"], 10.0)


if __name__ == "__main__":
    unittest.main()
