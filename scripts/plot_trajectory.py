#!/usr/bin/env python3
"""Plot measured outcomes; unavailable outputs are separate from wrong ones."""
import argparse
import json
from pathlib import Path
import matplotlib.pyplot as plt
from matplotlib.ticker import MultipleLocator

LABELS = {
    "vision_raw": "Raw camera",
    "vision_base": "Camera + confidence",
    "vision_absence": "Camera + missing-crater confidence",
    "track_base": "Tracking + confidence",
    "track_absence": "Tracking + missing-crater confidence",
}


def plot(source, output):
    data = json.loads(source.read_text())
    rows = data["overall"]
    fig, ax = plt.subplots(figsize=(10.5, 4.6), layout="constrained")
    fig.patch.set_facecolor("#f7f8fa")
    ax.set_facecolor("#f7f8fa")
    colors = {"correct": "#197865", "wrong": "#c15535", "unavailable": "#c8d1d9"}
    left = [0]*len(rows)
    for field, label in (("correct", "Correct"), ("wrong", "Wrong"), ("unavailable", "No estimate")):
        values = [rows[k][field] for k in LABELS]
        bars = ax.barh(list(LABELS.values()), values, left=left, color=colors[field], label=label, height=.63)
        for bar, value in zip(bars, values, strict=True):
            if value:
                ax.text(bar.get_x()+value/2, bar.get_y()+bar.get_height()/2, str(value), va="center", ha="center",
                        color="#17272d" if field=="unavailable" else "white", fontsize=12, fontweight="bold")
        left = [a+b for a,b in zip(left, values, strict=True)]
    ax.invert_yaxis()
    ax.set_xlim(0, data["frames"])
    ax.xaxis.set_major_locator(MultipleLocator(15))
    ax.set_xlabel("Frames (10 sequences × 9 frames)")
    tracked = rows["track_base"]
    fig.suptitle(f'Detected-crater tracker: {tracked["correct"]} correct, {tracked["wrong"]} wrong', fontsize=16, fontweight="bold")
    ax.legend(loc="lower center", bbox_to_anchor=(.5,-.31), ncol=3, frameon=False)
    ax.spines[["top","right","left"]].set_visible(False)
    ax.tick_params(axis="y",length=0)
    fig.savefig(output, dpi=160)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("output", type=Path)
    a = p.parse_args()
    plot(a.source,a.output)
