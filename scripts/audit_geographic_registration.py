#!/usr/bin/env python3
"""Align alternate imagery to a label-source raster without navigation truth."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from io import BytesIO
import json
from pathlib import Path
import shutil
import urllib.request

import numpy as np

HEADER = b"P5\n256 256\n65535\n"
OFFSETS = tuple(sorted(((x,y) for y in range(-12,13) for x in range(-12,13)),
                       key=lambda p: (p[0]**2+p[1]**2,p[1],p[0])))
BLOCKS = tuple((x,y) for y in (24,76,128,180) for x in (24,76,128,180))
TRAIN = np.array([(i//4+i%4)%2==0 for i in range(16)])
VALIDATE = ~TRAIN


def gradients(image):
    if image.shape != (256,256) or not np.isfinite(image).all():
        raise ValueError("Expected a finite 256x256 raster")
    y,x = np.gradient(image.astype(np.float64))
    return x,y


def score_offsets(reference, alternate):
    rx,ry = gradients(reference)
    ax,ay = gradients(alternate)
    scores = np.empty((len(OFFSETS),len(BLOCKS)))
    for j,(x,y) in enumerate(BLOCKS):
        a = rx[y:y+48:2,x:x+48:2]
        b = ry[y:y+48:2,x:x+48:2]
        e = np.sum(a*a+b*b)
        for i,(dx,dy) in enumerate(OFFSETS):
            c = ax[y+dy:y+dy+48:2,x+dx:x+dx+48:2]
            d = ay[y+dy:y+dy+48:2,x+dx:x+dx+48:2]
            den = np.sqrt(e*np.sum(c*c+d*d))
            if den <= 0:
                raise ValueError("Constant alignment block")
            scores[i,j] = np.abs(a*c+b*d).sum()/den
    return scores


def choose(scores):
    fit = np.median(scores[:,TRAIN],axis=1)
    test = np.median(scores[:,VALIDATE],axis=1)
    selected = int(np.argmax(fit))
    independently = int(np.argmax(test))
    zero = OFFSETS.index((0,0))
    gain = float(test[selected]-test[zero])
    n = int(np.sum(scores[selected,VALIDATE]>scores[zero,VALIDATE]))
    distance = float(np.linalg.norm(np.array(OFFSETS[selected])-OFFSETS[independently]))
    verified = gain>=.01 and n>=6 and distance<=2
    return {"selected_xy":OFFSETS[selected], "validation_best_xy":OFFSETS[independently],
            "validation_zero":float(test[zero]), "validation_selected":float(test[selected]),
            "validation_gain":gain, "validation_blocks_improved":n, "independent_offset_error_px":distance,
            "verified":bool(verified), "applied_xy":OFFSETS[selected] if verified else (0,0)}


def read_pgm(path):
    raw=path.read_bytes()
    if not raw.startswith(HEADER) or len(raw)!=len(HEADER)+256*256*2:
        raise ValueError("Invalid PGM raster")
    return np.frombuffer(raw[len(HEADER):],dtype=">u2").astype(np.float64).reshape(256,256)


def shift_catalog(path, shift):
    dx,dy=shift
    rows=[]
    count=0
    for line in path.read_text().splitlines():
        ident,x1,y1,x2,y2,incidence=line.split("\t")
        box=[float(x1)+dx,float(y1)+dy,float(x2)+dx,float(y2)+dy]
        if 0<=box[0]<box[2]<=256 and 0<=box[1]<box[3]<=256:
            rows.append("\t".join([ident,*(str(v) for v in box),incidence]))
        else:
            count+=1
    path.write_text("".join(row+"\n" for row in rows))
    return count


def read_reference(url):
    with urllib.request.urlopen(url,timeout=30) as response:
        data=response.read()
    raster=np.load(BytesIO(data),allow_pickle=False)
    return raster


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source_data",type=Path)
    p.add_argument("output_data",type=Path)
    p.add_argument("report",type=Path)
    p.add_argument("--reference-cache",type=Path)
    a=p.parse_args()
    if a.source_data.resolve()==a.output_data.resolve():
        raise ValueError("Diagnostic must never overwrite frozen evaluation data")
    shutil.copytree(a.source_data,a.output_data,dirs_exist_ok=True)
    meta=json.loads((a.source_data/"holdout-provenance.json").read_text())
    def audit(tile):
        name=tile["name"]
        cache=a.reference_cache/f"{name}.npy" if a.reference_cache else None
        if cache and cache.exists():
            reference=np.load(cache,allow_pickle=False)
        else:
            reference=read_reference(tile["reference_url"])
            if cache:
                cache.parent.mkdir(parents=True,exist_ok=True)
                np.save(cache,reference,allow_pickle=False)
        result={}
        for side in "ab":
            r=choose(score_offsets(reference,read_pgm(a.source_data/name/f"{side}.pgm")))
            r["dropped_labels"]=shift_catalog(a.output_data/name/f"{side}_catalog.tsv",r["applied_xy"])
            result[side]=r
            print(name,side,r,flush=True)
        return name,result
    with ThreadPoolExecutor(max_workers=3) as pool:
        results=dict(pool.map(audit,meta["tiles"]))
    a.report.write_text(json.dumps(results,indent=2)+"\n")


if __name__=="__main__":
    main()
