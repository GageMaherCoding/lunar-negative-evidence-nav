#!/usr/bin/env python3
"""Verify the acquired fixture and independently reproduce its map audit."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import numpy as np
from geographic_fixture import restore
from prepare_second_geographic_holdout import audit
from audit_geographic_registration import read_pgm, shift_catalog


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fixture",type=Path);parser.add_argument("output",type=Path)
    args=parser.parse_args();source=args.fixture;nominal=args.output/"nominal";aligned=args.output/"aligned"
    restore(source/"fixture.zip",source/"fixture-sha256.json",nominal)
    meta=json.loads((nominal/"holdout-provenance.json").read_text())
    hashes=json.loads((source/"reference-sha256.json").read_text())
    shutil.copytree(nominal,aligned,dirs_exist_ok=True)
    for tile in meta["tiles"]:
        name=tile["name"];path=source/"reference"/f"{name}.npy"
        if hashlib.sha256(path.read_bytes()).hexdigest()!=hashes[path.name]:raise ValueError("Reference checksum mismatch")
        reference=np.load(path,allow_pickle=False)
        for side in "ab":
            computed=audit(reference,read_pgm(nominal/name/f"{side}.pgm"))
            recorded=tile["passes"][side]["alignment"]
            if json.loads(json.dumps(computed))!=recorded or not computed["accepted_alignment"]:
                raise ValueError(f"Alignment audit differs for {name}/{side}")
            shift_catalog(aligned/name/f"{side}_catalog.tsv",computed["applied_xy"])
        print("Verified",name,flush=True)


if __name__=="__main__":main()
