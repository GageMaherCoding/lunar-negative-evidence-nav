#!/usr/bin/env python3
"""Generate fixed spatial occlusion conditions and replay recorded detectors."""
import argparse
import hashlib
import random
import shutil
from pathlib import Path
from degrade_camera_frames import HEADER, PIXELS, SIZE, degrade
from infer_frame_detections import frames
from replay_visibility_study import verify_replay

CONDITIONS = ("original", "interior", "double_noise")
VARIANTS = ("column", "spatial", "adapted")


def spatial_damage(raw, name, condition):
    if len(raw)!=len(HEADER)+PIXELS.size or not raw.startswith(HEADER):
        raise ValueError("Invalid 96x96 camera raster")
    if condition=="original":
        return raw
    rng=random.Random(int.from_bytes(hashlib.sha256((name+":spatial").encode()).digest()[:8],"big"))
    if condition=="interior":
        rectangles=[(rng.randint(8,46),rng.randint(8,40),42,48)]
    elif condition=="double_noise":
        raw=degrade(raw,name,"noise")
        rectangles=[(rng.randint(4,12),rng.randint(4,48),34,36),
                    (rng.randint(50,58),rng.randint(4,48),34,36)]
    else:
        raise ValueError("Unknown spatial damage condition")
    pixels=list(PIXELS.unpack_from(raw,len(HEADER)))
    for left,top,width,height in rectangles:
        for y in range(top,top+height):
            start=y*SIZE+left
            pixels[start:start+width]=[0]*width
    return HEADER+PIXELS.pack(*pixels)


def prepare(root,count):
    source=root/"column"/"original"
    names=frames(source,count)
    for condition in CONDITIONS:
        for variant in VARIANTS:
            target=root/variant/condition
            if target==source:
                continue
            target.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(source/"frames.csv",target/"frames.csv")
            for name in names:
                raw=(source/f"{name}.pgm").read_bytes()
                (target/f"{name}.pgm").write_bytes(spatial_damage(raw,name,condition))


def replay(root,recorded,count):
    prepare(root,count)
    for condition in CONDITIONS:
        for variant in VARIANTS:
            source=recorded/("column" if variant=="spatial" else variant)/condition
            verify_replay(root/variant/condition,source,count)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("count",type=int)
    p.add_argument("--replay",type=Path)
    a=p.parse_args()
    if a.replay:
        replay(a.root,a.replay,a.count)
    else:
        prepare(a.root,a.count)


if __name__=="__main__":
    main()
