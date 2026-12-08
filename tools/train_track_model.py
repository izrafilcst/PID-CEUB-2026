#!/usr/bin/env python3
"""Compare track classifiers on labeled capture CSVs and optionally export the MLP."""

import argparse
from collections import Counter
import csv
from dataclasses import dataclass
import math
from pathlib import Path
import random
import re
import sys

LABELS = ("straight", "wide", "tight", "crossing")
LABEL_IDS = {label: idx for idx, label in enumerate(LABELS)}
LABEL_IDS.update({str(idx): idx for idx in range(len(LABELS))})
SENSORS = tuple(f"s{i}" for i in range(8))
FRAME_FIELDS = (*SENSORS, "rpmL", "rpmR", "errorTenthsMm", "confidencePct")
FRAME_LIMITS = ((0, 1000),) * 8 + ((-32768, 32767),) * 3 + ((0, 100),)
INPUT_COUNT = 2 * len(FRAME_FIELDS)
HIDDEN_COUNT = 8
FEATURE_VERSION = 1
TIGHT = LABEL_IDS["tight"]
STRAIGHT = LABEL_IDS["straight"]


@dataclass(frozen=True)
class Window:
    features: tuple
    label: int


def normalize(raw):
    """Feature v1, in the same order and scales as TrackModel.cpp."""
    channels = tuple(min(1000, max(0, value)) / 1000 for value in raw[:8])
    left, right, error, confidence = raw[8:]
    return (*channels,
            max(-2000, min(2000, left)) / 2000,
            max(-2000, min(2000, right)) / 2000,
            max(-1000, min(1000, error)) / 1000,
            min(100, max(0, confidence)) / 100)


def integer_in_range(text, name, minimum, maximum):
    if not re.fullmatch(r"[+-]?[0-9]+", text.strip()):
        raise ValueError(f"{name} deve ser um inteiro entre {minimum} e {maximum}")
    value = int(text)
    if not minimum <= value <= maximum:
        raise ValueError(f"{name} fora do intervalo [{minimum}, {maximum}]")
    return value


def read_sessions(path):
    sessions = {}
    previous_frames = {}
    with path.open(newline="", encoding="utf-8-sig") as handle:
        reader = csv.DictReader(handle, strict=True)
        fields = reader.fieldnames or []
        missing = {"session", "label", *FRAME_FIELDS}.difference(fields)
        if missing:
            raise ValueError(f"colunas ausentes: {', '.join(sorted(missing))}")
        if len(set(fields)) != len(fields) or any(not field.strip() for field in fields):
            raise ValueError("cabeçalho com colunas duplicadas ou vazias")
        for row in reader:
            try:
                if None in row or None in row.values():
                    raise ValueError("número de colunas difere do cabeçalho")
                session = row["session"].strip()
                if not session:
                    raise ValueError("session não pode ficar vazia")
                label = row["label"].strip()
                if label not in LABEL_IDS:
                    raise ValueError(f"label inválido: {label!r}")
                frame = normalize(tuple(integer_in_range(row[name], name, minimum, maximum)
                                        for name, (minimum, maximum)
                                        in zip(FRAME_FIELDS, FRAME_LIMITS)))
                windows = sessions.setdefault(session, [])
                if session in previous_frames:
                    windows.append(Window(frame + previous_frames[session], LABEL_IDS[label]))
                previous_frames[session] = frame
            except ValueError as exc:
                raise ValueError(f"linha {reader.line_num}: {exc}") from exc
    if not sessions:
        raise ValueError("captura sem amostras")
    for session, windows in sessions.items():
        if not windows:
            raise ValueError(f"sessão {session!r} precisa de pelo menos duas amostras")
    return sessions


def split_sessions(sessions, seed, validation=None):
    if len(sessions) < 2:
        raise ValueError("use pelo menos duas sessões completas")
    counts = {session: Counter(window.label for window in windows)
              for session, windows in sessions.items()}
    remaining = sum(counts.values(), Counter())
    all_labels = set(range(len(LABELS)))
    if all_labels.difference(remaining):
        raise ValueError("as capturas precisam incluir as quatro classes em janelas completas")

    if validation is None:
        candidates = sorted(sessions)
        random.Random(seed).shuffle(candidates)
        target = max(1, round(len(candidates) * 0.2))
        validation = []
        # Reserve at least one tight example for validation, keeping all four classes for training.
        candidates.sort(key=lambda session: counts[session][TIGHT] == 0)
        for session in candidates:
            after_split = remaining - counts[session]
            if all_labels.issubset(after_split):
                validation.append(session)
                remaining = after_split
                if len(validation) == target:
                    break
    else:
        if len(validation) != len(set(validation)):
            raise ValueError("sessões de validação repetidas")
        unknown = set(validation).difference(sessions)
        if unknown:
            raise ValueError(f"sessões de validação desconhecidas: {', '.join(sorted(unknown))}")
        for session in validation:
            remaining.subtract(counts[session])

    missing_labels = [name for label, name in enumerate(LABELS) if remaining[label] < 1]
    if missing_labels:
        raise ValueError(f"faltam classes no treino: {', '.join(missing_labels)}")
    if not any(counts[session][TIGHT] for session in validation):
        raise ValueError("a validação precisa de janelas tight em sessões reservadas")
    return sorted(set(sessions).difference(validation)), sorted(validation)


def rule(features):
    for start in range(5):
        if all(value >= 0.5 for value in features[start:start + 4]):
            return LABEL_IDS["crossing"]
    wheel_difference = abs(features[8] - features[9]) * 2000
    error = abs(features[10]) * 1000
    error_change = abs(features[10] - features[22]) * 1000
    if wheel_difference >= 300 or error >= 300 or error_change >= 150:
        return TIGHT
    if wheel_difference >= 100 or error >= 120 or error_change >= 50:
        return LABEL_IDS["wide"]
    return STRAIGHT


@dataclass(frozen=True)
class Tree:
    label: int
    feature: int = 0
    threshold: float = 0
    left: "Tree | None" = None
    right: "Tree | None" = None

    def predict(self, features):
        node = self
        while node.left is not None:
            node = node.left if features[node.feature] <= node.threshold else node.right
        return node.label


def train_tree(windows, depth=3):
    counts = Counter(window.label for window in windows)
    best_label = min(counts, key=lambda label: (-counts[label], label))
    if depth == 0 or len(counts) == 1:
        return Tree(best_label)

    size = len(windows)
    # Maximize summed class concentration, equivalent to minimizing weighted Gini.
    best_score = sum(count * count for count in counts.values()) / size
    best_split = None
    for feature in range(INPUT_COUNT):
        ordered = sorted(windows, key=lambda window: window.features[feature])
        right = [counts[label] for label in range(len(LABELS))]
        left = [0] * len(LABELS)
        for index in range(1, size):
            window = ordered[index - 1]
            left[window.label] += 1
            right[window.label] -= 1
            threshold = window.features[feature]
            if threshold == ordered[index].features[feature]:
                continue
            score = (sum(count * count for count in left) / index
                     + sum(count * count for count in right) / (size - index))
            if score > best_score:
                best_score = score
                best_split = feature, threshold, ordered, index

    if best_split is None:
        return Tree(best_label)
    feature, threshold, ordered, index = best_split
    return Tree(best_label, feature, threshold,
                train_tree(ordered[:index], depth - 1),
                train_tree(ordered[index:], depth - 1))


def affine(features, weights, bias):
    return [offset + sum(weight * value for weight, value in zip(row, features))
            for row, offset in zip(weights, bias)]


@dataclass
class MLP:
    hidden_weights: list
    hidden_bias: list
    output_weights: list
    output_bias: list

    def forward(self, features):
        hidden = [max(0.0, value)
                  for value in affine(features, self.hidden_weights, self.hidden_bias)]
        logits = affine(hidden, self.output_weights, self.output_bias)
        peak = max(logits)
        scores = [math.exp(logit - peak) for logit in logits]
        total = sum(scores)
        return hidden, [score / total for score in scores]

    def predict(self, features):
        _, scores = self.forward(features)
        best = max(range(len(scores)), key=scores.__getitem__)
        return best, scores[best]


def train_mlp(windows, seed, epochs):
    rng = random.Random(seed)

    def initial_weights(neurons, inputs):
        limit = math.sqrt(6 / (inputs + neurons))
        return [[rng.uniform(-limit, limit) for _ in range(inputs)] for _ in range(neurons)]

    model = MLP(initial_weights(HIDDEN_COUNT, INPUT_COUNT), [0.05] * HIDDEN_COUNT,
                initial_weights(len(LABELS), HIDDEN_COUNT), [0.0] * len(LABELS))
    ordered = list(windows)
    for epoch in range(epochs):
        rng.shuffle(ordered)
        rate = 0.04 / (1 + epoch / 10)
        for window in ordered:
            hidden, output_gradient = model.forward(window.features)
            output_gradient[window.label] -= 1.0
            hidden_gradient = [
                sum(delta * weights[i]
                    for delta, weights in zip(output_gradient, model.output_weights))
                if activation > 0 else 0.0
                for i, activation in enumerate(hidden)
            ]
            for inputs, deltas, weights, biases in (
                (hidden, output_gradient, model.output_weights, model.output_bias),
                (window.features, hidden_gradient, model.hidden_weights, model.hidden_bias),
            ):
                for i, gradient in enumerate(deltas):
                    step = rate * gradient
                    biases[i] -= step
                    for j, value in enumerate(inputs):
                        weights[i][j] -= step * value
    return model


def metrics(expected, predicted):
    confusion = [[0] * len(LABELS) for _ in LABELS]
    for truth, prediction in zip(expected, predicted):
        confusion[truth][prediction] += 1
    tight_count = sum(confusion[TIGHT])
    correct = sum(confusion[label][label] for label in range(len(LABELS)))
    return {
        "accuracy": correct / len(expected),
        "tight_recall": confusion[TIGHT][TIGHT] / tight_count,
        "tight_as_straight": confusion[TIGHT][STRAIGHT],
        "tight_count": tight_count,
        "confusion": confusion,
    }


def export_weights(model, path):
    def literals(values):
        if not all(math.isfinite(value) for value in values):
            raise ValueError("o treino produziu pesos não finitos")
        return ", ".join(f"{value:.9e}f" for value in values)

    def matrix(name, values, rows, columns):
        lines = [f"    {{{literals(row)}}}," for row in values]
        return "\n".join([f"constexpr float {name}[{rows}][{columns}] = {{", *lines, "};"])

    header = [
        "#pragma once",
        "// Gerado por tools/train_track_model.py.",
        "namespace TrackWeights {",
        f"constexpr int FEATURE_VERSION = {FEATURE_VERSION};",
        f"constexpr int INPUT_COUNT = {INPUT_COUNT};",
        f"constexpr int HIDDEN_COUNT = {HIDDEN_COUNT};",
        f"constexpr int LABEL_COUNT = {len(LABELS)};",
        matrix("HIDDEN_WEIGHTS", model.hidden_weights, "HIDDEN_COUNT", "INPUT_COUNT"),
        f"constexpr float HIDDEN_BIAS[HIDDEN_COUNT] = {{{literals(model.hidden_bias)}}};",
        matrix("OUTPUT_WEIGHTS", model.output_weights, "LABEL_COUNT", "HIDDEN_COUNT"),
        f"constexpr float OUTPUT_BIAS[LABEL_COUNT] = {{{literals(model.output_bias)}}};",
        "} // namespace TrackWeights",
        "",
    ]
    path.write_text("\n".join(header), encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path, help="captura CSV com session e label")
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--epochs", type=int, default=25)
    parser.add_argument("--validation-session", action="append", metavar="ID",
                        help="reserva a sessão inteira; informe uma vez por sessão escolhida")
    parser.add_argument("--export", type=Path, metavar="HEADER",
                        help="exporta o MLP para a header C++ indicada")
    args = parser.parse_args()
    if args.epochs < 1:
        parser.error("--epochs deve ser maior que zero")
    if args.export and args.export.resolve() == args.csv.resolve():
        parser.error("--export deve apontar para um arquivo diferente do CSV")

    try:
        sessions = read_sessions(args.csv)
        training_ids, validation_ids = split_sessions(sessions, args.seed, args.validation_session)
        training = [window for session in training_ids for window in sessions[session]]
        validation = [window for session in validation_ids for window in sessions[session]]
        tree = train_tree(training)
        model = train_mlp(training, args.seed, args.epochs)
        print(f"Seed {args.seed}, {args.epochs} épocas")
        print(f"Treino ({len(training)} janelas): {', '.join(training_ids)}")
        print(f"Validação ({len(validation)} janelas): {', '.join(validation_ids)}")
        expected = [window.label for window in validation]
        predictions = (
            ("regra", [rule(window.features) for window in validation]),
            ("arvore", [tree.predict(window.features) for window in validation]),
            ("MLP", [model.predict(window.features)[0] for window in validation]),
        )
        for name, labels in predictions:
            report = metrics(expected, labels)
            print(f"{name:6s} acurácia {report['accuracy']:.3f}, "
                  f"tight recall {report['tight_recall']:.3f}, "
                  f"tight -> straight {report['tight_as_straight']}/{report['tight_count']}")
            print("  Matriz de confusão (straight, wide, tight, crossing):")
            for label, row in zip(LABELS, report["confusion"]):
                print(f"  {label:8s} " + " ".join(f"{count:6d}" for count in row))
        if args.export:
            export_weights(model, args.export)
            print(f"MLP exportado em {args.export}")
    except (OSError, ValueError, csv.Error) as exc:
        parser.exit(2, f"erro: {exc}\n")


if __name__ == "__main__":
    main()
