#!/usr/bin/env python3
"""Validate and summarize paired image/crater fusion trials."""
import argparse
import csv
import json
import math
import statistics
from pathlib import Path

CONDITIONS = ("original", "alternating_removal")
METHODS = ("image", "positive", "all", "image_proposals", "gated_positive", "gated_all", "gated_latent")
PAIRS = ("holdout_highland_199", "holdout_highland_214", "holdout_reiner_401")
TRUTHS = ("true_x", "true_y", "true_roll", "true_scale")
ERRORS = ("center_error_px", "roll_error_deg", "relative_scale_error")


def load_table(path, conditions, pairs=PAIRS):
    keys = {(p, s, t, c, m) for p in pairs for s in "ab" for t in range(4) for c in conditions for m in METHODS}
    rows = {}
    with path.open(newline="") as source:
        for row in csv.DictReader(source):
            key = row["pair"], row["query_side"], int(row["trial"]), row["condition"], row["method"]
            if key in rows or key not in keys:
                raise ValueError(f"Unexpected or duplicate key: {key}")
            for field in (*TRUTHS, *ERRORS, "pred_x", "pred_y", "pred_roll", "pred_scale", "image_score", "positive_score", "all_score", "latent_score"):
                row[field] = float(row[field])
                if not math.isfinite(row[field]):
                    raise ValueError(f"Nonfinite {field}: {key}")
            for field in ("observed", "candidates", "shortlist", "admitted", "matched", "expected", "joint_success"):
                row[field] = int(row[field])
                if row[field] < 0:
                    raise ValueError(f"Negative {field}: {key}")
            expected = int(all(row[e] <= bound for e, bound in zip(ERRORS, (4, 7.5, .125), strict=True)))
            if row["joint_success"] != expected or not 1 <= row["admitted"] <= row["shortlist"] <= 37 or not 0 <= row["image_score"] <= 1:
                raise ValueError(f"Inconsistent score or candidate count: {key}")
            if row["matched"] > min(row["observed"], row["expected"]):
                raise ValueError(f"Inconsistent matching: {key}")
            rows[key] = row
    if rows.keys() != keys:
        raise ValueError("Missing paired trials")
    for p in pairs:
        for s in "ab":
            for t in range(4):
                for condition in conditions:
                    base = rows[p, s, t, condition, "image_proposals"]
                    for method in METHODS:
                        row = rows[p, s, t, condition, method]
                        for field in (*TRUTHS, "observed", "candidates", "shortlist", "admitted"):
                            if row[field] != base[field]:
                                raise ValueError("Methods do not share inputs")
                        if method.startswith("gated_") and row["image_score"] < base["image_score"] - .02000000001:
                            raise ValueError("Selected pose lies outside image gate")
    return rows


def load(path, pairs=PAIRS):
    rows = load_table(path, CONDITIONS, pairs)
    for p in pairs:
        for s in "ab":
            for t in range(4):
                a = rows[p, s, t, "original", "image"]
                b = rows[p, s, t, "alternating_removal", "image"]
                if b["observed"] != (a["observed"] + 1) // 2:
                    raise ValueError("Observation removal inconsistent")
                for field in (*TRUTHS, *ERRORS, "pred_x", "pred_y", "pred_roll", "pred_scale", "image_score"):
                    if a[field] != b[field]:
                        raise ValueError("Image baseline differs across conditions")
    return rows


def compare(a, b):
    return {"gained": sum(x["joint_success"] > y["joint_success"] for x, y in zip(a, b, strict=True)),
            "lost": sum(x["joint_success"] < y["joint_success"] for x, y in zip(a, b, strict=True))}


def summarize_condition(rows, condition, pairs=PAIRS):
    by_method = {method: [rows[p, s, t, condition, method] for p in pairs for s in "ab" for t in range(4)] for method in METHODS}
    result = {"methods": {}, "gated_all_comparisons": {}}
    for method, cases in by_method.items():
        result["methods"][method] = {
            "joint_success": sum(r["joint_success"] for r in cases), "trials": len(cases),
            "median_errors": {e: statistics.median(r[e] for r in cases) for e in ERRORS},
            "by_tile": {p: sum(r["joint_success"] for r in cases if r["pair"] == p) for p in pairs},
            "vs_image": compare(cases, by_method["image"]),
        }
        result["gated_all_comparisons"][method] = compare(by_method["gated_all"], cases)
    return result


def meets_primary(result):
    methods = result["methods"]
    return (methods["gated_all"]["joint_success"] > methods["gated_positive"]["joint_success"] and methods["gated_all"]["joint_success"] >= methods["image_proposals"]["joint_success"])


def summarize(rows, pairs=PAIRS):
    result = {condition: summarize_condition(rows, condition, pairs) for condition in CONDITIONS}
    result["primary_criterion_met"] = meets_primary(result["original"])
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cases", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text(json.dumps(summarize(load(args.cases)), indent=2, allow_nan=False) + "\n")


if __name__ == "__main__":
    main()
