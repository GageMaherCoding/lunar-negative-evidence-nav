#!/usr/bin/env python3
"""Build a portable, self-contained visual inspector for measured C++ results."""
import argparse
import base64
import csv
import json
import struct
import zlib
from pathlib import Path


def png_chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind+data) & 0xffffffff)


def display_png(path, width=256, height=256):
    # Display-only percentile stretch. The localizer used the original 16-bit data.
    raw = path.read_bytes()
    header = f"P5\n{width} {height}\n65535\n".encode()
    if not raw.startswith(header) or len(raw) != len(header)+width*height*2:
        raise ValueError(f"Unexpected PGM format: {path}")
    pixels = struct.unpack(f">{width*height}H", raw[len(header):])
    sorted_pixels = sorted(pixels)
    tail = len(pixels)*2//100
    lo, hi = sorted_pixels[tail], sorted_pixels[-tail-1]
    if hi <= lo:
        raise ValueError("Cannot display a constant raster")
    display = bytes(max(0,min(255,round((p-lo)*255/(hi-lo)))) for p in pixels)
    scanlines = b"".join(b"\0"+display[y*width:(y+1)*width] for y in range(height))
    png = (b"\x89PNG\r\n\x1a\n" +
           png_chunk(b"IHDR", struct.pack(">IIBBBBB",width,height,8,0,0,0,0)) +
           png_chunk(b"IDAT",zlib.compress(scanlines,9)) + png_chunk(b"IEND",b""))
    return "data:image/png;base64,"+base64.b64encode(png).decode("ascii")


def read_csv(path):
    with path.open(newline="") as source:
        return list(csv.DictReader(source))


def build(data, results, template, output):
    meta = json.loads((data/"provenance.json").read_text())
    images = {}
    for pair in meta["pairs"]:
        name = pair["pair"]
        images[name] = {side: display_png(data/name/f"{side}.pgm") for side in "ab"}
    payload = {"pairs":meta["pairs"], "images":images,
               "retrieval":read_csv(results/"retrieval.csv"),
               "rankings":read_csv(results/"rankings.csv"),
               "latent":read_csv(results/"latent_replay.csv"),
               "shortlist":read_csv(results/"shortlist.csv")}
    text = template.read_text()
    if text.count("/*INSPECTOR_DATA*/") != 1:
        raise ValueError("Missing or duplicate data marker")
    encoded=json.dumps(payload,separators=(",",":")).replace("<","\\u003c")
    output.write_text(text.replace("/*INSPECTOR_DATA*/",encoded))
    print(f"Visual inspector: {output} ({output.stat().st_size:,} bytes)")


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data",type=Path)
    parser.add_argument("results",type=Path)
    parser.add_argument("template",type=Path)
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    build(args.data,args.results,args.template,args.output)
