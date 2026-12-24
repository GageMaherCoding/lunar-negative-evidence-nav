#!/usr/bin/env python3
"""Build an offline sequence viewer from real orbital rasters and verified case rows."""
import argparse
import csv
import json
from pathlib import Path
from build_inspector import display_png
from summarize_trajectory import summarize, TILES, METHODS


def build(root, highland, march, template, output):
    summary = summarize(root)
    sequences = {}
    for study, data in zip(TILES, (highland, march), strict=True):
        frames = root / study / "frames"
        with (root / study / "trajectory-cases.csv").open() as f:
            for row in csv.DictReader(f):
                key = row["pair"]+"_"+row["query_side"]
                if key not in sequences:
                    other = "b" if row["query_side"] == "a" else "a"
                    sequences[key] = {"map": display_png(data/row["pair"]/f"{other}.pgm"),
                                      "pair": row["pair"], "side": row["query_side"], "frames": {}}
                sequence = sequences[key]["frames"]
                step = row["step"]
                if step not in sequence:
                    sequence[step] = {"camera": None if int(row["visible_pixels"]) == 0 else
                                      display_png(frames/f'{row["frame"]}.pgm',96,96), "methods": {}}
                sequence[step]["methods"][row["method"]] = row
    if len(sequences) != summary["sequences"] or any(len(s["frames"]) != 9 for s in sequences.values()):
        raise ValueError("Incomplete inspector inputs")
    payload = {"summary": summary, "sequences": sequences, "methods": METHODS}
    text = template.read_text()
    if text.count("/*SEQUENCE_DATA*/") != 1:
        raise ValueError("Expected one data placeholder")
    output.write_text(text.replace("/*SEQUENCE_DATA*/", json.dumps(payload,separators=(",",":")).replace("<","\\u003c")))
    print(f"Sequence inspector: {output} ({output.stat().st_size:,} bytes)")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("root", "highland", "march", "template", "output"):
        p.add_argument(name, type=Path)
    a = p.parse_args()
    build(a.root,a.highland,a.march,a.template,a.output)
