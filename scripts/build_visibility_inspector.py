#!/usr/bin/env python3
"""Build an offline viewer using actual camera rasters and recorded estimates."""
import argparse
import csv
import json
import math
import struct
from pathlib import Path
from build_inspector import display_png
from summarize_fusion import load_table, METHODS
from summarize_visibility import CONDITIONS,VARIANTS


def read_circles(path):
    rows={}
    with path.open(newline="") as source:
        for row in csv.DictReader(source):
            rows.setdefault(row["frame"],[]).append([float(row[k]) for k in ("x","y","diameter")])
    return rows


def visible_columns(path):
    raw=path.read_bytes();header=b"P5\n96 96\n65535\n"
    if not raw.startswith(header) or len(raw)!=len(header)+96*96*2:
        raise ValueError("Bad frame raster")
    pixels=struct.unpack(">9216H",raw[len(header):])
    return [any(pixels[y*96+x]!=0 for y in range(96)) for x in range(96)]


def retained(circles,valid):
    return [c for c in circles if all(valid[x] for x in range(math.floor(47.5+c[0]-c[2]/2),math.ceil(47.5+c[0]+c[2]/2)+1))]


def dataset(title,data,study,recorded):
    metadata=json.loads((data/"holdout-provenance.json").read_text())
    pairs={p["name"]:{"m_per_px":p["geotransform"][1],"passes":{k:v["product_id"] for k,v in p["passes"].items()},
                       "maps":{s:display_png(data/p["name"]/f"{s}.pgm") for s in "ab"}} for p in metadata["tiles"]}
    names=tuple(pairs)
    frames={};rows={};circles={};mask={}
    for condition in CONDITIONS:
        frames[condition]={};mask[condition]={};rows[condition]={};circles[condition]={}
        for p in names:
            for side in "ab":
                for trial in range(4):
                    frame=f"{p}_{side}_{trial}"
                    path=study/"ordinary"/condition/f"{frame}.pgm"
                    frames[condition][frame]=display_png(path,96,96)
                    mask[condition][frame]=visible_columns(path)
        for variant in VARIANTS:
            table=load_table(recorded/variant/condition/"fusion-cases.csv",(condition,),names)
            source=recorded/("ordinary" if variant=="visibility" else variant)/condition/"frame-observations.csv"
            detections=read_circles(source)
            by_frame={};used={}
            for p in names:
                for side in "ab":
                    for trial in range(4):
                        frame=f"{p}_{side}_{trial}"
                        raw=detections.get(frame,[])
                        chosen=raw if variant=="ordinary" else retained(raw,mask[condition][frame])
                        by_frame[frame]={m:table[p,side,trial,condition,m] for m in METHODS}
                        if len(chosen)!=by_frame[frame]["image"]["observed"]:
                            raise ValueError(f"Detector display count differs from C++: {frame} {variant} {condition}")
                        used[frame]=chosen
            rows[condition][variant]=by_frame;circles[condition][variant]=used
    return {"title":title,"pairs":pairs,"frames":frames,"mask":mask,"rows":rows,"circles":circles}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("template",type=Path);p.add_argument("output",type=Path)
    p.add_argument("--study",nargs=4,action="append",metavar=("TITLE","DATA","REPLAY","RESULTS"),required=True)
    a=p.parse_args()
    payload=[dataset(title,Path(data),Path(study),Path(results)) for title,data,study,results in a.study]
    template=a.template.read_text()
    if template.count("/*VISIBILITY_DATA*/")!=1:raise ValueError("Expected exactly one data marker")
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text(template.replace("/*VISIBILITY_DATA*/",json.dumps(payload,separators=(",",":"),allow_nan=False).replace("<","\\u003c")))
    print(f"Visibility inspector: {a.output} ({a.output.stat().st_size:,} bytes)")


if __name__=="__main__":main()
