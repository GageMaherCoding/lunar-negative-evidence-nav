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
