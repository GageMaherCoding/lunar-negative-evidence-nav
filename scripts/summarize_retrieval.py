#!/usr/bin/env python3
"""Summarize retrieval output; the localizer itself is C++."""
import argparse
import collections
import csv
import json
import platform
import statistics
from pathlib import Path


def summarize(path):
    groups = collections.defaultdict(list)
    for row in csv.DictReader(path.open()):
        groups[(row["pair"], row["split"], row["method"])].append(row)
    result = []
    for (pair, split, method), rows in groups.items():
        errors = [float(r["error_px"]) for r in rows if float(r["error_px"]) >= 0]
        result.append({
            "pair": pair, "split": split, "method": method, "windows": len(rows),
            "within_4px": sum(int(r["within_4px"]) for r in rows),
            "unresolved": len(rows)-len(errors),
            "median_error_px": statistics.median(errors) if errors else None,
            "median_error_m": statistics.median(float(r["error_m"]) for r in rows if float(r["error_m"]) >= 0) if errors else None,
            "shortlist_hits": sum(int(r["shortlist_hit"]) for r in rows),
            "median_shortlist_size": statistics.median(int(r["shortlist_size"]) for r in rows),
            "median_total_search_ms": statistics.median(float(r["search_ms"]) for r in rows),
        })
    return {"platform": platform.platform(), "machine": platform.machine(),
            "timing_scope": "all four similarity metrics, fusion, and shortlist together; excludes data loading",
            "results": result}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text(json.dumps(summarize(args.csv), indent=2)+"\n")
