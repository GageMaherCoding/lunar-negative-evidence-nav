# Camera-image stress test: frozen protocol

The image-guided method recovered 24/24 fresh poses even after approximately
half the crater observations were removed. That test did not actually degrade
the photographic signal. This experiment freezes the existing fusion gate,
proposal count, map offsets, camera poses (seed 20270205), detector settings,
and all ranking models. With the same 24 poses, create two separately altered
16-bit camera rasters from the original exported rasters:

- **Noise**: add independent uniform integer noise with maximum amplitude half
  the original raster's 90th-minus-10th percentile pixel value (nearest-rank
  percentiles, sorted sample index floor((n-1)*q)). Use Python's `random.Random`
  seeded with the first eight bytes (big-endian) of SHA256(frame name UTF-8).
  Round the maximum amplitude down to an integer, draw integer offsets
  inclusively between its negative and positive values, and clip to the
  valid 16-bit range. This is intentionally artificial
  noise relative to each frame's contrast, not a sensor-calibrated model.
- **Obscuration**: replace columns 32 through 63 inclusive with zero intensity,
  hiding one third of the width of the 96×96 frame. This is a black artificial
  obstruction, not a physically rendered lunar shadow.

Run the cached pretrained detector anew on each altered raster with identical
preprocessing and confidence settings. The image matcher must read that
same altered 16-bit raster. No detections are deleted artificially. Compare
all seven fixed methods from the fusion protocol against the previously
recorded original-image results. The original image matcher used the rendered
floating-point image before 16-bit export; the stressed image matcher uses
the exact exported/altered raster. This tiny quantization difference is a
limitation of the paired comparison. Do not tune the gate or other settings.

Report correct poses by condition and tile, paired gains/losses relative to
the original image matcher within each condition, median position/rotation/
scale errors, and the number of observations retained. A successful negative-
evidence result still requires gated-all to beat gated-positive and at least
match image-proposals. Preserve failures. These are two stresses of the same
24 poses and the same inspected sites, not new independent geography.
