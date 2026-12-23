#!/usr/bin/env python3
"""Validate the pixel-coordinate conversion independently of model inference."""
from infer_frame_detections import filtered

# Identical camera-space circle center/size under both input adapters.
native={"boxes":[[108,118,128,138],[70,80,89,99]],"scores":[.9,.9]}
resized={"boxes":[[(108-80)*256/96,(118-80)*256/96,(128-80)*256/96,(138-80)*256/96]],"scores":[.9]}
assert filtered(native,True)==filtered(resized,False)==[("-10","0","20")]
assert not filtered({"boxes":[[110,110,120,120]],"scores":[.5]},True)
assert not filtered({"boxes":[[80,90,100,110]],"scores":[.99]},True)
print("Frame adapter coordinate checks passed.")

# Explicit experimental size still rejects duplicate, missing and unsafe names.
from pathlib import Path
from tempfile import TemporaryDirectory
from infer_frame_detections import frames
with TemporaryDirectory() as folder:
    path = Path(folder)
    (path / "frames.csv").write_text("frame\na_0\na_1\n")
    assert frames(path, 2) == ["a_0", "a_1"]
    for invalid, count in (("frame\na_0\na_0\n", 2),
                           ("frame\na_0\n", 2),
                           ("frame\n../outside\n", 1)):
        (path / "frames.csv").write_text(invalid)
        try:
            frames(path, count)
        except ValueError:
            pass
        else:
            raise AssertionError("Invalid frame manifest accepted")
