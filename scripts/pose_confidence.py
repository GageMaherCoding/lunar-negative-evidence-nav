#!/usr/bin/env python3
"""Compare offline acceptance rankings without changing any selected pose."""
import argparse
import json
from pathlib import Path
from summarize_fusion import PAIRS, load_table
from summarize_visibility import CONDITIONS, VARIANTS

STUDIES = {
    "highland_reiner": ("visibility-aware-fusion", PAIRS),
    "march_impact": ("second-geographic-visibility",
                     ("holdout_march_368", "holdout_march_370")),
}
METRICS = {
    "image": lambda r: r["image_score"],
    "matched": lambda r: r["matched"],
    "positive": lambda r: r["positive_score"],
    "all": lambda r: r["all_score"],
    "latent": lambda r: r["latent_score"],
    "missing_only": lambda r: r["all_score"] - r["positive_score"],
}
COVERAGES = (50, 75, 100)
COUNTS = ("correct_accepted", "wrong_accepted", "correct_refused", "wrong_refused")


def acceptance(rows, metric, percent):
    """Selection uses score and case identity, not ground truth."""
    def key(r):
        return (-METRICS[metric](r), r["pair"], r["query_side"], int(r["trial"]))

    n = len(rows)
    if percent not in COVERAGES or n == 0 or n * percent % 100:
        raise ValueError("Acceptance count must be an exact positive integer")
    ids = [(r["pair"], r["query_side"], int(r["trial"])) for r in rows]
    if len(set(ids)) != n:
        raise ValueError("Duplicated camera pose")
    ordered = sorted(rows, key=key)
    count = n * percent // 100
    accepted, refused = ordered[:count], ordered[count:]
    ca = sum(r["joint_success"] for r in accepted)
    cr = sum(r["joint_success"] for r in refused)
    return {
        "correct_accepted": ca, "wrong_accepted": count - ca,
        "correct_refused": cr, "wrong_refused": n - count - cr,
    }


def summarize_group(rows):
    return {str(p): {m: acceptance(rows, m, p) for m in METRICS}
            for p in COVERAGES}


def aggregate(groups):
    return {str(p): {m: {key: sum(g[str(p)][m][key] for g in groups)
                        for key in COUNTS}
                     for m in METRICS}
            for p in COVERAGES}


def analyze(root):
    groups = {}
    for study, (folder, pairs) in STUDIES.items():
        for v in VARIANTS:
            for c in CONDITIONS:
                rows = load_table(root / folder / v / c / "fusion-cases.csv", (c,), pairs)
                selected = [rows[p, s, t, c, "gated_positive"]
                            for p in pairs for s in "ab" for t in range(4)]
                groups[study, v, c] = summarize_group(selected)
    aggregate_pipeline = {v: aggregate([g for (s, v2, c), g in groups.items() if v == v2])
                          for v in VARIANTS}
    aggregate_condition = {v: {c: aggregate([groups[s, v, c] for s in STUDIES])
                               for c in CONDITIONS} for v in VARIANTS}
    return {
        "comparison": "offline ranking of the same gated-positive estimate",
        "groups": {s: {v: {c: groups[s, v, c] for c in CONDITIONS}
                        for v in VARIANTS} for s in STUDIES},
        "by_pipeline": aggregate_pipeline,
        "by_pipeline_condition": aggregate_condition,
    }


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("results", type=Path)
    p.add_argument("output", type=Path)
    a = p.parse_args()
    a.output.write_text(json.dumps(analyze(a.results), indent=2, allow_nan=False) + "\n")


if __name__ == "__main__":
    main()
