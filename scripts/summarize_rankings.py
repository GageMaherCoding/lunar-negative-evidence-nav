#!/usr/bin/env python3
"""Report probability calibration and localization risk at matched availability."""
import argparse
import collections
import csv
import json
import math
import statistics
from pathlib import Path

MODELS = ("constant", "size", "conditioned")
RANKERS = ("pixel_rank", "constant_positive", "constant_all", "size_positive",
           "size_all", "conditioned_positive", "conditioned_all", "reversed_conditioned_all")
COVERAGES = (.25, .5, .75, 1.0)
TOLERANCES = (2, 4, 8, 12)


def read_csv(path):
    with path.open(newline="") as source:
        return list(csv.DictReader(source))


def summarize(directory):
    calibration = collections.defaultdict(list)
    for row in read_csv(directory / "calibration.csv"):
        calibration[row["split"]].append(row)
    calibration_results = []
    for split, rows in calibration.items():
        truth = [int(r["detected"]) for r in rows]
        for model in MODELS:
            probabilities = [float(r[model]) for r in rows]
            bins = []
            for lower in range(0, 10, 2):
                indices = [i for i, p in enumerate(probabilities) if lower/10 <= p < (lower+2)/10]
                if indices:
                    bins.append({"lower": lower/10, "upper": (lower+2)/10,
                                 "count": len(indices),
                                 "mean_prediction": statistics.mean(probabilities[i] for i in indices),
                                 "empirical_frequency": statistics.mean(truth[i] for i in indices)})
            calibration_results.append({"split": split, "model": model, "observations": len(rows),
                "detected": sum(truth), "brier": statistics.mean((p-y)**2 for p,y in zip(probabilities,truth,strict=True)),
                "negative_log_likelihood": -statistics.mean(math.log(p if y else 1-p) for p,y in zip(probabilities,truth,strict=True)),
                "reliability_bins": bins})

    by_pair = collections.defaultdict(list)
    by_split = collections.defaultdict(list)
    for row in read_csv(directory / "rankings.csv"):
        by_pair[(row["pair"],row["method"])].append(row)
        by_split[(row["split"],row["method"])].append(row)
    def summarize_group(key, rows, group):
        ordered = sorted(rows, key=lambda r: -float(r["gap"]))
        errors = [float(r["error_px"]) for r in rows]
        risks = []
        for coverage in COVERAGES:
            n = round(coverage * len(rows))
            errors_over = sum(float(r["error_px"])>4 for r in ordered[:n])
            risks.append({"coverage": coverage, "accepted": n, "errors": errors_over, "conditional_error": errors_over/n})
        return {group: key[0], "method": key[1], "windows": len(rows),
                "success_counts": {str(t):sum(error<=t for error in errors) for t in TOLERANCES},
                "median_error_px": statistics.median(errors),
                "p95_error_px": statistics.quantiles(errors,n=100,method="inclusive")[94],
                "risk_at_matched_coverage": risks}
    return {"calibration": calibration_results,
            "models": read_csv(directory/"models.csv"),
            "rankings_by_pair": [summarize_group(key,rows,"pair") for key,rows in by_pair.items()],
            "rankings_by_split": [summarize_group(key,rows,"split") for key,rows in by_split.items()]}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text(json.dumps(summarize(args.directory), indent=2)+"\n")
