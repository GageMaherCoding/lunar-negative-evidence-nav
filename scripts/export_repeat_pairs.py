#!/usr/bin/env python3
"""Export archived LROC repeat pairs; no localization or model fitting in Python."""
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np

PAIRS = (
    ("controlled", "development", 22),
    ("controlled_same_sun", "development", 22),
    ("controlled_tile59", "development", 59),
    ("controlled_king", "transfer", 349),
)
THRESHOLD = 0.662857


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write_pgm(path, image):
    if image.shape != (256, 256) or not np.isfinite(image).all():
        raise ValueError(f"{path}: expected finite 256 x 256 I/F")
    if np.min(image) < 0 or np.max(image) > 1:
        raise ValueError(f"{path}: I/F outside supported [0,1] encoding")
    pixels = np.rint(image.astype(np.float64) * 65535).astype(">u2")
    path.write_bytes(b"P5\n256 256\n65535\n" + pixels.tobytes())


def write_catalog(path, labels, incidence):
    rows = []
    for item in sorted(labels, key=lambda label: label["id"]):
        x, y, w, h = map(float, item["bbox"])
        if not all(np.isfinite([x, y, w, h])) or w <= 0 or h <= 0:
            raise ValueError("Invalid annotation")
        if item.get("truncated", False) or w < 5 or h < 5:
            continue
        if x < 0 or y < 0 or x + w > 256 or y + h > 256:
            continue  # catalog is limited to complete in-tile boxes
        pixels = incidence[int(np.floor(y)):int(np.ceil(y+h)),
                           int(np.floor(x)):int(np.ceil(x+w))]
        if not pixels.size or not np.isfinite(pixels).all():
            raise ValueError(f"Invalid incidence for annotation {item['id']}")
        rows.append([item["id"], x, y, x+w, y+h, float(np.mean(pixels))])
    with path.open("w") as out:
        for row in rows:
            out.write("\t".join(str(v) for v in row) + "\n")
    return len(rows)


def write_detections(path, detections):
    boxes, scores = detections["boxes"], detections["scores"]
    if len(boxes) != len(scores):
        raise ValueError("Detector box/score lengths differ")
    count = 0
    with path.open("w") as out:
        for i, (box, score) in enumerate(zip(boxes, scores, strict=True)):
            x1, y1, x2, y2 = map(float, box)
            score = float(score)
            if not all(np.isfinite([x1, y1, x2, y2, score])):
                raise ValueError("Nonfinite detector output")
            if x2 <= x1 or y2 <= y1 or not 0 <= score <= 1:
                raise ValueError("Invalid detector box or score")
            if score >= THRESHOLD and x1 >= 0 and y1 >= 0 and x2 <= 256 and y2 <= 256:
                out.write(f"{i}\t{x1}\t{y1}\t{x2}\t{y2}\t{score}\n")
                count += 1
    return count


def export(source, destination):
    destination.mkdir(parents=True, exist_ok=True)
    manifest = []
    provenance = {"confidence_threshold": THRESHOLD, "encoding": "PGM P5 unsigned 16-bit big-endian, round(I/F*65535)", "pairs": []}
    for name, split, image_id in PAIRS:
        src = source / "work" / name
        dst = destination / name
        dst.mkdir(exist_ok=True)
        metadata = json.loads((src / "metadata.json").read_text())
        if metadata["image_id"] != image_id:
            raise ValueError(f"Unexpected image_id for {name}")
        transform = metadata["geotransform"]
        if transform[2] != 0 or transform[4] != 0 or transform[1] != -transform[5]:
            raise ValueError("Only unrotated square-pixel maps are supported")
        labels = json.loads((src / "labels.json").read_text())["annotations"]
        inputs = [src / "pair.npz", src / "metadata.json", src / "labels.json"]
        counts = {}
        with np.load(src / "pair.npz", allow_pickle=False) as arrays:
            if not arrays["archive_coverage_mask"].all():
                raise ValueError(f"{name}: full archive coverage required by protocol")
            for side in ("a", "b"):
                write_pgm(dst / f"{side}.pgm", arrays[f"{side}_iof"])
                counts[f"{side}_catalog"] = write_catalog(dst / f"{side}_catalog.tsv", labels, arrays[f"{side}_incidence_deg"])
                detection_path = src / "detections" / f"contrast_{side}.json"
                counts[f"{side}_detections"] = write_detections(dst / f"{side}_detections.tsv", json.loads(detection_path.read_text()))
                inputs.append(detection_path)
        manifest.append([name, split, str(image_id),
                         metadata["passes"]["a"]["product_id"],
                         metadata["passes"]["b"]["product_id"], str(transform[1])])
        provenance["pairs"].append({
            "pair": name, "split": split, "image_id": image_id,
            "geotransform": transform, "effective_grid_resolution_m": metadata["effective_grid_resolution_m"],
            "archive_site_page": metadata["archive_site_page"],
            "sombench_labels": metadata["sombench_label_url"],
            "pass_ids": {side: metadata["passes"][side]["product_id"] for side in ("a", "b")},
            "source_sha256": {str(p.relative_to(source)): sha256(p) for p in inputs},
            "output_sha256": {p.name: sha256(p) for p in sorted(dst.iterdir()) if p.is_file()},
            "counts": counts,
        })
    (destination / "manifest.tsv").write_text("".join("\t".join(line)+"\n" for line in manifest))
    (destination / "provenance.json").write_text(json.dumps(provenance, indent=2)+"\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    export(args.source, args.destination)
