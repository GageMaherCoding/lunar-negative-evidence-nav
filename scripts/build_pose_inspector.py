#!/usr/bin/env python3
"""Package real image previews and recorded pose results for offline inspection."""
import argparse
import json
from pathlib import Path

from build_inspector import display_png, read_csv
from summarize_pose import METHODS, PAIRS


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("results", type=Path)
    parser.add_argument("template", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--hybrid-results", type=Path)
    args = parser.parse_args()
    meta = json.loads((args.data / "provenance.json").read_text())
    images = {pair: {side: display_png(args.data / pair / f"{side}.pgm")
                     for side in "ab"} for pair in PAIRS}
    rows = {kind: read_csv(args.results / name) for kind, name in
            (("repeat", "pose-cases.csv"), ("same", "pose-same-pass.csv"))}
    for condition in rows.values():
        if len(condition) != len(PAIRS)*2*8*len(METHODS):
            raise ValueError("Incomplete pose cases; run make pose-check")
    if args.hybrid_results:
        hybrid = read_csv(args.hybrid_results / "hybrid-cases.csv")
        for condition in ("nominal", "thinned", "thinned_clutter"):
            subset = [r for r in hybrid if r["condition"] == condition]
            if len(subset) != len(PAIRS)*2*16*7:
                raise ValueError("Incomplete hybrid stress cases; run make hybrid-check")
            rows["hybrid_"+condition] = subset
    data = {"images": images, "pairs": meta["pairs"], "rows": rows}
    template = args.template.read_text()
    if template.count("/*POSE_DATA*/") != 1:
        raise ValueError("Expected exactly one data placeholder")
    payload = json.dumps(data, separators=(",", ":")).replace("<", "\\u003c")
    args.output.write_text(template.replace("/*POSE_DATA*/", payload))
    print(f"Pose inspector: {args.output} ({args.output.stat().st_size:,} bytes)")


if __name__ == "__main__":
    main()
