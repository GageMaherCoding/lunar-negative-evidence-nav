#!/usr/bin/env python3
"""Summarize paired image corruption trials against the clean views."""
import argparse
import json
import statistics
from pathlib import Path
from summarize_fusion import PAIRS, METHODS, TRUTHS, load, load_table, summarize_condition, meets_primary, compare


CONDITIONS = ("noise", "occlusion")


def summarize(clean_cases, stress_dir):
    clean = load(clean_cases)
    result = {"original": summarize_condition(clean, "original")}
    ids = [(p,s,t) for p in PAIRS for s in "ab" for t in range(4)]
    for condition in CONDITIONS:
        rows = load_table(stress_dir / condition / "fusion-cases.csv", (condition,))
        summary = summarize_condition(rows, condition)
        for method in METHODS:
            current = [rows[key + (condition, method)] for key in ids]
            baseline = [clean[key + ("original", method)] for key in ids]
            if any(a[f] != b[f] for a,b in zip(current,baseline,strict=True) for f in TRUTHS):
                raise ValueError("Stress camera truths differ from original")
            summary["methods"][method]["vs_original_same_method"] = compare(current, baseline)
        summary["median_observations"] = statistics.median(rows[key + (condition, "image")]["observed"] for key in ids)
        summary["primary_criterion_met"] = meets_primary(summary)
        result[condition] = summary
    result["original"]["median_observations"] = statistics.median(clean[key + ("original", "image")]["observed"] for key in ids)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("clean_cases",type=Path)
    parser.add_argument("stress_dir",type=Path)
    parser.add_argument("output",type=Path)
    args = parser.parse_args()
    args.output.write_text(json.dumps(summarize(args.clean_cases,args.stress_dir),indent=2,allow_nan=False)+"\n")


if __name__ == "__main__":
    main()
