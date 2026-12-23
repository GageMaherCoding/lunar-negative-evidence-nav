#!/usr/bin/env python3
"""Acquire fixed SomBench repeat-pass holdout tiles; no navigation or fitting."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import shutil
import sys

import numpy as np

from export_repeat_pairs import sha256, write_catalog, write_detections, write_pgm, THRESHOLD

# Protocol-defined selection. Never substitute a tile or pass based on results.
TILES = (
    ("holdout_highland_199", 199, ("M1143819090L", "M1128508096L", "M151895211L"),
     ("M1153239715R", "M1229745530L", "M1137928176R")),
    ("holdout_highland_214", 214, ("M1143819090L", "M1128508096L", "M151895211L"),
     ("M1153239715R", "M1229745530L", "M1137928176R")),
    ("holdout_march_369", 369, ("M1144964287R", "M1114334439R", "M1129638457L"),
     ("M1197927842R", "M1182637218R", "M1302615763R")),
    ("holdout_reiner_401", 401, ("M1145177302R", "M1145177302L"),
     ("M1167561301L", "M1167547085R", "M1167547085L")),
)


def integrate_grid(scene, band, x, y, spacing):
    """Average uniformly spaced point samples within each physical integration cell."""
    cell = max(1.2, spacing)
    count = max(1, int(np.ceil(cell / scene.resolution_m - 1e-8)))
    offsets = ((np.arange(count) + .5) / count - .5) * cell
    samples = scene.sample_band(
        band, (x[:, None] + offsets).ravel(), (y[:, None] + offsets).ravel(),
    )
    return samples.reshape(len(y), count, len(x), count).mean(axis=(1, 3))


def contrast_chip(image):
    lo, hi = np.percentile(image, [10, 90])
    if hi <= lo:
        raise ValueError("Constant reflectance chip")
    return np.rint(46 + (image - lo) * 29 / (hi - lo)).clip(0, 255).astype(np.uint8)


def acquire(spec, dest):
    from prepare_apollo_pair import DATASET, SITE_PAGE, FlightPass
    from prepare_controlled_pair import archive_angles, read_label_chip, select_alignment
    name, tile, first, second = spec
    image, labels, _, reference = read_label_chip(tile, f"{DATASET}/annotations_test.json")
    _, _, region, label_pass = Path(image["source_image"]).stem.split("_")
    archive_url = SITE_PAGE.rsplit("/", 1)[0] + "/NAC_PHO_" + region
    angles = archive_angles(archive_url, {*first, *second, label_pass})
    left, dx, rx, top, ry, dy = image["geotransform"]
    if rx or ry or dx <= 0 or not np.isclose(dx, -dy) or (image["width"], image["height"]) != (256, 256):
        raise ValueError("Expected unrotated square 256px grid")
    x = left + (np.arange(256) + .5) * dx
    y = top + (np.arange(256) + .5) * dy
    label_scene = FlightPass.load(label_pass, region)
    source = label_scene.reflectance(x, y)
    valid = (reference != image["nodata"]) & np.isfinite(source)
    if not valid.any():
        raise ValueError("No label-source overlap")
    correlation = float(np.corrcoef(source[valid], reference[valid])[0, 1])
    if not np.isfinite(correlation) or correlation < .95:
        raise ValueError(f"Label-source alignment r={correlation:.4f}")
    projection = lambda p: (p.projection_latitude_deg, p.projection_longitude_deg, p.projection_radius_km)
    target = dest / name
    target.mkdir(parents=True, exist_ok=True)
    metadata = {
        "name": name, "tile_id": tile, "split": "official SomBench test; navigation transfer",
        "label_url": f"{DATASET}/annotations_test.json",
        "reference_url": f"{DATASET}/{image['file_name']}",
        "archive_site": archive_url, "geotransform": image["geotransform"],
        "integration_cell_m": max(1.2, dx), "label_source_pearson_r": correlation, "passes": {},
    }
    products = []
    for side, choices in (("a", first), ("b", second)):
        rejected = []
        for pid in choices:
            try:
                scene = FlightPass.load(pid, region)
                if projection(scene) != projection(label_scene):
                    raise ValueError("Archive projection differs from label source")
                nominal = integrate_grid(scene, 0, x, y, dx)
                if not np.isfinite(nominal).all():
                    raise ValueError("Incomplete nominal reflectance coverage")
                reverse = angles[pid]["signed_incidence_deg"] * angles[label_pass]["signed_incidence_deg"] < 0
                shift, diagnostic = select_alignment(reference, nominal, labels, reverse)
                xx, yy = x + shift[0] * dx, y + shift[1] * dy
                iof = integrate_grid(scene, 0, xx, yy, dx) if any(shift) else nominal
                incidence = integrate_grid(scene, 3, xx, yy, dx)
                if not np.isfinite(iof).all() or not np.isfinite(incidence).all() or not ((0 <= incidence) & (incidence <= 180)).all():
                    raise ValueError("Incomplete or invalid archive coverage")
                write_pgm(target / f"{side}.pgm", iof)
                count = write_catalog(target / f"{side}_catalog.tsv", labels, incidence)
                np.save(target / f"{side}_input.npy", contrast_chip(iof), allow_pickle=False)
            except ValueError as error:
                rejected.append({"pass": pid, "reason": str(error)})
                print(f"{name} {side}: reject {pid}: {error}", flush=True)
                continue
            metadata["passes"][side] = {
                **vars(scene), "archive_angles": angles[pid], "alignment": diagnostic,
                "catalog_count": count, "coverage_pixels": int(iof.size), "rejected": rejected,
            }
            products.append(scene.product_id)
            print(f"{name} {side}: {pid}, {count} complete labels; alignment {shift}; source r={correlation:.4f}", flush=True)
            break
        else:
            raise ValueError(f"{name} {side}: no verified pass: {rejected}")
    manifest = [name, "transfer", str(tile), *products, str(dx)]
    return manifest, metadata


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model_project", type=Path)
    parser.add_argument("development_data", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--workers", type=int, default=2)
    args = parser.parse_args()
    source = args.model_project.resolve()
    sys.path.insert(0, str(source))
    sys.path.insert(0, str(source / "scripts"))
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    lines = (args.development_data / "manifest.tsv").read_text().splitlines()
    for row in lines:
        name = row.split("\t")[0]
        shutil.copytree(args.development_data / name, output / name, dirs_exist_ok=True)
    successful = []
    failures = {}
    with ThreadPoolExecutor(max_workers=args.workers) as pool:
        futures = [(spec, pool.submit(acquire, spec, output)) for spec in TILES]
        for spec, future in futures:
            try:
                successful.append(future.result())
            except (ValueError, OSError, KeyError, RuntimeError) as error:
                # Log a failed acquisition, but never swap sites or quietly suppress it.
                failures[spec[0]] = f"{type(error).__name__}: {error}"
                print(f"FAILED {spec[0]}: {failures[spec[0]]}", flush=True)
    provenance = {"confidence_threshold": THRESHOLD, "tiles": [], "acquisition_failures": failures}
    if successful:
        import os
        os.environ["HF_HUB_OFFLINE"] = "1"
        os.environ.setdefault("HF_HOME", str(source / "work/huggingface"))
        os.environ.setdefault("MPLCONFIGDIR", str(source / "work/matplotlib"))
        import torch
        from infer_nac import load_model, detect
        torch.set_num_threads(4)
        checkpoint = source / "work/model/NAC_ni_lfm_ps8_s44.ckpt"
        config = source / "work/model/backbone.yaml"
        model = load_model(checkpoint, config)
        provenance["detector"] = {"checkpoint_sha256": sha256(checkpoint),
                                  "backbone_config_sha256": sha256(config), "torch": str(torch.__version__)}
        for manifest, metadata in successful:
            folder = output / manifest[0]
            for side in "ab":
                chip = np.load(folder / f"{side}_input.npy", allow_pickle=False)
                detections = detect(model, chip)
                count = write_detections(folder / f"{side}_detections.tsv", detections)
                metadata["passes"][side]["filtered_detections"] = count
                print(f"{manifest[0]} {side}: {count} retained whole-tile detections", flush=True)
            metadata["file_sha256"] = {p.name: sha256(p) for p in sorted(folder.iterdir()) if p.is_file()}
            provenance["tiles"].append(metadata)
            lines.append("\t".join(manifest))
    (output / "manifest.tsv").write_text("\n".join(lines) + "\n")
    (output / "holdout-provenance.json").write_text(json.dumps(provenance, indent=2, allow_nan=False) + "\n")
    if not successful:
        raise SystemExit("No new sites acquired. See holdout-provenance.json.")


if __name__ == "__main__":
    main()
