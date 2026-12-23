#!/usr/bin/env python3
"""Reconstruct all fixed camera rasters and replay the recorded detectors."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
from degrade_camera_frames import generate
from infer_frame_detections import frames, replay

CONDITIONS=("original","noise","occlusion")


def verify_replay(directory, record, count):
    names=frames(directory,count)
    provenance=json.loads((record/"frame-detector-provenance.json").read_text())
    if set(names)!=set(provenance["frames"]):raise ValueError("Detector provenance frame set mismatch")
    for name in names:
        digest=hashlib.sha256((directory/f"{name}.pgm").read_bytes()).hexdigest()
        if digest!=provenance["frames"][name]["pgm_sha256"]:
            raise ValueError(f"Camera raster checksum mismatch:{name}")
    replay(directory,record/"frame-observations.csv",count)
    for name in names:
        count_rows=len((directory/f"{name}.tsv").read_text().splitlines())
        if count_rows!=provenance["frames"][name]["retained"]:
            raise ValueError(f"Replay observation count mismatch:{name}")


def build(root, recorded, count=24):
    ordinary=root/"ordinary"
    generate(ordinary/"original",ordinary,count)
    for condition in CONDITIONS:
        source=ordinary/condition
        verify_replay(source,recorded/"ordinary"/condition,count)
        for variant in ("visibility","adapted"):
            target=root/variant/condition
            target.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(source/"frames.csv",target/"frames.csv")
            for name in frames(source,count):
                shutil.copyfile(source/f"{name}.pgm",target/f"{name}.pgm")
            verify_replay(target,recorded/("ordinary" if variant=="visibility" else "adapted")/condition,count)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory",type=Path);parser.add_argument("recorded",type=Path)
    parser.add_argument("--single-count",type=int)
    parser.add_argument("--expected-count",type=int,default=24)
    args=parser.parse_args()
    if args.single_count:verify_replay(args.directory,args.recorded,args.single_count)
    else:build(args.directory,args.recorded,args.expected_count)


if __name__=="__main__":main()
