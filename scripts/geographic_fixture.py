#!/usr/bin/env python3
"""Pack or restore the small, attributed data subset used by the fixed replay."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import zipfile

FILES = tuple(f"{side}{suffix}" for side in "ab"
              for suffix in (".pgm", "_catalog.tsv", "_detections.tsv"))


def digest(data):
    return hashlib.sha256(data).hexdigest()


def expected_files(manifest):
    names = []
    for line in manifest.decode().splitlines():
        name, split, *_ = line.split("\t")
        if not re.fullmatch(r"[A-Za-z0-9_-]+", name) or name in names or split not in ("development", "transfer"):
            raise ValueError("Invalid fixture manifest")
        names.append(name)
    if not names:
        raise ValueError("Empty fixture manifest")
    return {"manifest.tsv", "holdout-provenance.json", *(f"{name}/{file}" for name in names for file in FILES)}


def pack(data, archive, hashes):
    paths = sorted(expected_files((data / "manifest.tsv").read_bytes()))
    contents = {p: (data / p).read_bytes() for p in paths}
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as out:
        for p, contents_bytes in contents.items():
            item = zipfile.ZipInfo(p)
            item.compress_type = zipfile.ZIP_DEFLATED
            item.external_attr = 0o644 << 16
            out.writestr(item, contents_bytes)
    hashes.write_text(json.dumps({p: digest(c) for p,c in contents.items()}, indent=2) + "\n")


def restore(archive, hashes, output):
    expected = json.loads(hashes.read_text())
    with zipfile.ZipFile(archive) as src:
        names = src.namelist()
        if len(names) != len(set(names)) or set(names) != set(expected):
            raise ValueError("Fixture contains unexpected or duplicate files")
        if set(names) != expected_files(src.read("manifest.tsv")):
            raise ValueError("Fixture members differ from manifest")
        contents = {p: src.read(p) for p in names}
    if any(digest(c) != expected[p] for p,c in contents.items()):
        raise ValueError("Fixture checksum mismatch")
    # Only validated, manifest-defined relative paths are written.
    for p,c in contents.items():
        target = output / p
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(c)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("pack", "restore"))
    parser.add_argument("data", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("hashes", type=Path)
    args = parser.parse_args()
    if args.mode == "pack":
        pack(args.data, args.archive, args.hashes)
    else:
        restore(args.archive, args.hashes, args.data)


if __name__ == "__main__":
    main()
