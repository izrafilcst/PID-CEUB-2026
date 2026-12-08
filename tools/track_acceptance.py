#!/usr/bin/env python3
"""Analisa registros CSV de ensaios físicos de seguidor de linha."""

import argparse
import csv
import math
import statistics
import sys
from collections import defaultdict
from pathlib import Path


FIELDS = (
    "session", "configuration", "attempt", "elapsed_s", "left_track",
    "autonomous_stop", "stop_on_line", "stop_within_zone", "stop_hold_s", "evidence",
)
MIN_VALID_STREAK = 30
MIN_STOP_HOLD_S = 2.0


def _number(value, field, line):
    if value == "":
        return None
    try:
        number = float(value)
    except ValueError as exc:
        raise ValueError(f"linha {line}: {field} deve ser número finito ou vazio") from exc
    if not math.isfinite(number):
        raise ValueError(f"linha {line}: {field} deve ser finito")
    return number


def _boolean(value, field, line):
    if value == "":
        return None
    if value not in ("true", "false"):
        raise ValueError(f"linha {line}: {field} deve ser 'true', 'false' ou vazio")
    return value == "true"


def analyze_csv(path):
    """Retorna métricas por configuração; dados ausentes contam como tentativa inválida."""
    groups = defaultdict(lambda: {
        "attempts": 0, "valid_count": 0, "times": [], "streak": 0, "max_streak": 0,
    })
    last_attempt = {}
    with Path(path).open(newline="", encoding="utf-8-sig") as handle:
        reader = csv.DictReader(handle)
        if reader.fieldnames != list(FIELDS):
            raise ValueError("cabeçalho CSV incompatível; esperado: " + ",".join(FIELDS))
        for line, row in enumerate(reader, start=2):
            session = (row.get("session") or "").strip()
            configuration = (row.get("configuration") or "").strip()
            if not session or not configuration:
                raise ValueError(f"linha {line}: session e configuration são obrigatórios")
            try:
                attempt = int(row.get("attempt", ""))
            except (TypeError, ValueError) as exc:
                raise ValueError(f"linha {line}: attempt deve ser inteiro positivo") from exc
            if attempt <= 0:
                raise ValueError(f"linha {line}: attempt deve ser inteiro positivo")
            if attempt <= last_attempt.get(session, 0):
                raise ValueError(f"linha {line}: attempt deve crescer por session")
            last_attempt[session] = attempt

            elapsed = _number(row.get("elapsed_s", ""), "elapsed_s", line)
            hold = _number(row.get("stop_hold_s", ""), "stop_hold_s", line)
            left_track = _boolean(row.get("left_track", ""), "left_track", line)
            autonomous = _boolean(row.get("autonomous_stop", ""), "autonomous_stop", line)
            on_line = _boolean(row.get("stop_on_line", ""), "stop_on_line", line)
            in_zone = _boolean(row.get("stop_within_zone", ""), "stop_within_zone", line)
            evidence = (row.get("evidence") or "").strip()
            valid = (
                elapsed is not None and elapsed > 0 and hold is not None
                and left_track is False and autonomous is True and on_line is True
                and in_zone is True and hold >= MIN_STOP_HOLD_S and bool(evidence)
            )
            item = groups[configuration]
            item["attempts"] += 1
            if valid:
                item["valid_count"] += 1
                item["times"].append(elapsed)
                item["streak"] += 1
                item["max_streak"] = max(item["max_streak"], item["streak"])
            else:
                item["streak"] = 0

    configurations = {}
    for name, item in groups.items():
        times = item["times"]
        configurations[name] = {
            "attempts": item["attempts"],
            "valid_count": item["valid_count"],
            "valid_rate": item["valid_count"] / item["attempts"],
            "max_streak": item["max_streak"],
            "eligible": item["max_streak"] >= MIN_VALID_STREAK,
            "best_time_s": min(times) if times else None,
            "median_time_s": statistics.median(times) if times else None,
        }
    eligible = [name for name, stats in configurations.items() if stats["eligible"]]
    fastest = min(
        eligible,
        key=lambda name: (
            configurations[name]["best_time_s"], configurations[name]["median_time_s"]
        ),
        default=None,
    )
    return {"configurations": configurations, "fastest_eligible": fastest}


def write_report(result, output=sys.stdout):
    configs = result["configurations"]
    if not configs:
        print("Sem tentativas registradas; nenhuma configuração elegível.", file=output)
        return
    for name, stats in configs.items():
        best = "—" if stats["best_time_s"] is None else f"{stats['best_time_s']:.3f}s"
        median = "—" if stats["median_time_s"] is None else f"{stats['median_time_s']:.3f}s"
        print(
            f"{name}: validade {stats['valid_count']}/{stats['attempts']} "
            f"({stats['valid_rate']:.1%}); melhor {best}; mediana {median}; "
            f"série {stats['max_streak']}; elegível={'sim' if stats['eligible'] else 'não'}",
            file=output,
        )
    fastest = result["fastest_eligible"]
    print(f"Configuração elegível mais rápida: {fastest or 'nenhuma'}", file=output)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path, help="arquivo CSV de tentativas")
    args = parser.parse_args(argv)
    try:
        write_report(analyze_csv(args.csv))
    except (OSError, csv.Error, ValueError) as exc:
        print(f"Erro: {exc}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
