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
    parser.add_argument("--geographic", action="store_true", help="Display geographic holdout data only")
    parser.add_argument("--hybrid-results", type=Path)
    parser.add_argument("--frame-results", type=Path)
    parser.add_argument("--scale-resized", type=Path)
    parser.add_argument("--scale-native", type=Path)
    args = parser.parse_args()
    if args.geographic:
        meta = json.loads((args.data / "holdout-provenance.json").read_text())
        pairs = [{"pair": tile["name"], "pass_ids": {side: v["product_id"]
                  for side, v in tile["passes"].items()}, "map_m_per_px": tile["geotransform"][1]}
                 for tile in meta["tiles"]]
        if not pairs:
            raise ValueError("No verified geographic holdout pairs")
        images = {pair["pair"]: {side: display_png(args.data / pair["pair"] / f"{side}.pgm")
                                 for side in "ab"} for pair in pairs}
        cases = read_csv(args.results / "frame-cases.csv")
        rows = {}
        for source in ("archived", "frame"):
            subset = [r for r in cases if r["observation_source"] == source]
            expected = {p["pair"] for p in pairs}
            if len(subset) != len(pairs)*2*4*6 or {r["pair"] for r in subset} != expected:
                raise ValueError("Incomplete geographic pose cases")
            rows[f"frame_geographic_{source}"] = subset
        data = {"images": images, "pairs": pairs, "rows": rows,
                "circles": {"frame_geographic_frame": read_csv(args.results / "frame-observations.csv")}}
    else:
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
        circles = {}
        for label, directory in (("original", args.frame_results), ("resized", args.scale_resized), ("native", args.scale_native)):
            if not directory:
                continue
            frame = read_csv(directory / "frame-cases.csv")
            for source in ("archived", "frame"):
                if source == "archived" and label == "native":
                    continue  # same archived experiment as resized adapter
                subset = [r for r in frame if r["observation_source"] == source]
                if len(subset) != len(PAIRS)*2*4*6:
                    raise ValueError("Incomplete per-frame pose cases")
                key = f"frame_{label}_{source}"
                rows[key] = subset
                if source == "frame":
                    circles[key] = read_csv(directory / "frame-observations.csv")
        data = {"images": images, "pairs": meta["pairs"], "rows": rows, "circles": circles}
    template = args.template.read_text()
    if template.count("/*POSE_DATA*/") != 1:
        raise ValueError("Expected exactly one data placeholder")
    payload = json.dumps(data, separators=(",", ":")).replace("<", "\\u003c")
    args.output.write_text(template.replace("/*POSE_DATA*/", payload))
    print(f"Pose inspector: {args.output} ({args.output.stat().st_size:,} bytes)")


if __name__ == "__main__":
    main()
