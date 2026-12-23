#!/usr/bin/env python3
"""Run the locally cached NAC detector on C++ camera rasters, or replay circles."""
import argparse
import csv
import hashlib
import json
import math
import os
import re
import sys
from pathlib import Path
from time import perf_counter

THRESHOLD = .662857
TARGET = (46., 75.)
SIZE = 96
MODEL_SIZE = 256


def sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def frames(directory, expected_count=32):
    with (directory / "frames.csv").open(newline="") as source:
        names = [r["frame"] for r in csv.DictReader(source)]
    if expected_count < 1 or len(names) != expected_count or len(set(names)) != expected_count:
        raise ValueError(f"Expected {expected_count} unique frame IDs")
    if any(not re.fullmatch(r"[A-Za-z0-9_-]+", name) for name in names):
        raise ValueError("Invalid frame ID")
    return names


def filtered(result,native=False):
    circles = []
    if len(result["boxes"]) != len(result["scores"]):
        raise ValueError("Detector output lengths differ")
    for b, score in zip(result["boxes"],result["scores"],strict=True):
        x1,y1,x2,y2=map(float,b)
        if not all(math.isfinite(x) for x in (x1,y1,x2,y2,score)):
            raise ValueError("Nonfinite box/score")
        if not 0<=score<=1:
            raise ValueError("Detector score out of range")
        border=(MODEL_SIZE-SIZE)//2 if native else 0
        if score<THRESHOLD or not (border<=x1<x2<=MODEL_SIZE-border and border<=y1<y2<=MODEL_SIZE-border):
            continue
        scale=1 if native else SIZE/MODEL_SIZE
        d=math.sqrt((x2-x1)*(y2-y1))*scale
        x=(x1+x2)*scale/2-SIZE/2-border
        y=(y1+y2)*scale/2-SIZE/2-border
        bound=(SIZE-1)/2-d/2-1
        if abs(x)<=bound and abs(y)<=bound:
            circles.append(tuple(f"{v:.12g}" for v in (x,y,d)))
    return circles


def write_circles(directory,name,circles):
    (directory/f"{name}.tsv").write_text("".join("\t".join(row)+"\n" for row in circles))


def spatial_mask(frame):
    import numpy as np
    valid=np.broadcast_to(np.any(frame!=0,axis=0),frame.shape).copy()
    # A pixel is invalid if it belongs to any completely zero 8x8 window.
    if min(frame.shape)>=8:
        windows=np.lib.stride_tricks.sliding_window_view(frame==0,(8,8)).all(axis=(-1,-2))
        for dy in range(8):
            for dx in range(8):
                valid[dy:dy+windows.shape[0],dx:dx+windows.shape[1]] &= ~windows
    return valid


def visibility_adapted_chip(frame,spatial=False):
    """Suppress inferred digital blank regions before resizing/contrast normalization."""
    import numpy as np
    from PIL import Image
    if frame.shape!=(SIZE,SIZE) or not np.isfinite(frame).all() or not ((0<=frame)&(frame<=1)).all():
        raise ValueError("Invalid camera raster")
    visible=spatial_mask(frame) if spatial else np.broadcast_to(np.any(frame!=0,axis=0),frame.shape)
    if not visible.any():
        raise ValueError("No observable camera pixels")
    filled=frame.copy()
    filled[~visible]=np.median(frame[visible])
    padded=np.pad(filled,1,mode="edge")
    smooth=sum((1 if dy else 2)*(1 if dx else 2)*padded[1+dy:1+dy+SIZE,1+dx:1+dx+SIZE]
               for dy in (-1,0,1) for dx in (-1,0,1))/16
    resized=np.array(Image.fromarray(smooth.astype(np.float32)).resize((MODEL_SIZE,MODEL_SIZE),Image.Resampling.BILINEAR))
    mask=visible.astype(np.uint8)
    resized_valid=np.array(Image.fromarray(mask).resize((MODEL_SIZE,MODEL_SIZE),Image.Resampling.NEAREST)).astype(bool)
    lo,hi=np.percentile(resized[resized_valid],[10,90])
    if not hi>lo:
        raise ValueError("Constant observable camera pixels")
    chip=np.rint(TARGET[0]+(resized-lo)*(TARGET[1]-TARGET[0])/(hi-lo)).clip(0,255).astype(np.uint8)
    chip[~resized_valid]=60
    return chip,int(visible.sum() if spatial else visible.sum()//SIZE)


def infer(directory,source,native=False,expected_count=32,visibility_adapted=False,spatial_adapted=False):
    # The existing local model and package environment are reused, not downloaded.
    os.environ["HF_HUB_OFFLINE"]="1"
    os.environ.setdefault("HF_HOME",str(source/"work/huggingface"))
    os.environ.setdefault("MPLCONFIGDIR",str(source/"work/matplotlib"))
    sys.path.insert(0,str(source/"scripts"))
    import numpy as np
    import torch
    from PIL import Image
    from infer_nac import load_model, detect

    checkpoint=source/"work/model/NAC_ni_lfm_ps8_s44.ckpt"
    config=source/"work/model/backbone.yaml"
    names=frames(directory,expected_count)
    torch.set_num_threads(4)
    model=load_model(checkpoint,config)
    print("Cached detector loaded",flush=True)
    rows=[]
    meta={"checkpoint_sha256":sha256(checkpoint),"backbone_config_sha256":sha256(config),
          "torch_version":str(torch.__version__),"numpy_version":np.__version__,
          "confidence_threshold":THRESHOLD,"target_dn":TARGET,
          "adapter":"spatial_resize" if spatial_adapted else "visible_resize" if visibility_adapted else "native_pad" if native else "resize","frames":{}}
    header=b"P5\n96 96\n65535\n"
    for name in names:
        start=perf_counter()
        path=directory/f"{name}.pgm"
        raw=path.read_bytes()
        if not raw.startswith(header) or len(raw)!=len(header)+SIZE*SIZE*2:
            raise ValueError(f"Unexpected camera PGM {path}")
        frame=np.frombuffer(raw[len(header):],dtype=">u2").astype(np.float32).reshape(SIZE,SIZE)/65535
        if visibility_adapted or spatial_adapted:
            chip,visible_count=visibility_adapted_chip(frame,spatial_adapted)
        else:
            resized=frame if native else np.array(Image.fromarray(frame).resize((MODEL_SIZE,MODEL_SIZE),Image.Resampling.BILINEAR))
            lo,hi=np.percentile(resized,[10,90])
            if not hi>lo:
                raise ValueError(f"Constant frame {name}")
            chip=np.rint(TARGET[0]+(resized-lo)*(TARGET[1]-TARGET[0])/(hi-lo)).clip(0,255).astype(np.uint8)
            if native:
                padding=(MODEL_SIZE-SIZE)//2
                chip=np.pad(chip,padding,constant_values=60)
        result=detect(model,chip)
        circles=filtered(result,native)
        raw_json=directory/f"{name}-raw.json"
        raw_json.write_text(json.dumps(result,allow_nan=False)+"\n")
        write_circles(directory,name,circles)
        rows.extend((name,*circle) for circle in circles)
        meta["frames"][name]={"pgm_sha256":sha256(path),"chip_sha256":hashlib.sha256(chip.tobytes()).hexdigest(),
                              "raw_detection_sha256":sha256(raw_json),"retained":len(circles),
                              "raw_detections":len(result["boxes"])}
        if visibility_adapted:meta["frames"][name]["visible_columns"]=visible_count
        if spatial_adapted:meta["frames"][name]["visible_pixels"]=visible_count
        print(f"{name}: {len(circles)} usable circles in {perf_counter()-start:.2f} s",flush=True)
    with (directory/"frame-observations.csv").open("w",newline="") as sink:
        writer=csv.writer(sink,lineterminator="\n")
        writer.writerow(("frame","x","y","diameter"));writer.writerows(rows)
    (directory/"frame-detector-provenance.json").write_text(json.dumps(meta,indent=2)+"\n")


def replay(directory,observations,expected_count=32):
    names=frames(directory,expected_count)
    circles={name:[] for name in names}
    with observations.open(newline="") as source:
        for row in csv.DictReader(source):
            circles[row["frame"]].append(tuple(row[k] for k in ("x","y","diameter")))
    for name,items in circles.items():
        write_circles(directory,name,items)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory",type=Path)
    group=parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--model-project",type=Path)
    group.add_argument("--replay",type=Path)
    parser.add_argument("--expected-count", type=int, default=32)
    adapters=parser.add_mutually_exclusive_group()
    adapters.add_argument("--native-pad",action="store_true",help="Keep native 96px scale in 256px constant padding")
    adapters.add_argument("--visibility-adapted",action="store_true",help="Smooth and normalize only visible camera pixels")
    adapters.add_argument("--spatial-adapted",action="store_true",help="Infer spatial digitized zero regions before resizing")
    args=parser.parse_args()
    if args.model_project:infer(args.directory.resolve(),args.model_project.resolve(),args.native_pad,args.expected_count,args.visibility_adapted,args.spatial_adapted)
    else:replay(args.directory,args.replay,args.expected_count)


if __name__=="__main__":
    main()
