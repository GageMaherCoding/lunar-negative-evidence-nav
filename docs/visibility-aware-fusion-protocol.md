# Visibility-aware navigation: frozen response to camera damage

The earlier fusion stress revealed two weaknesses: noise overwhelms raw
brightness gradients; a black obstruction contributes a false edge to image
matching and is treated as ordinary terrain by crater scoring. The detector
also received a contrast-normalized image dominated by zero pixels. The new
method explicitly separates *observable* terrain from an absent observation.

## Fixed method

- Identify digital blank columns only when every pixel in a column is exactly
  zero. This is an observed artifact, not the corruption location from truth.
  It is a deliberately narrow mask heuristic, not a general shadow detector.
- Smooth both map and camera image using the normalized separable `[1,2,1]`
  kernel in x and y (edge replication). Use only camera gradient samples
  whose 5×5 support is free of blank pixels. The footprint, image metric,
  search grid and refinement are unchanged. This excludes the fake gradient
  at the edge of missing pixels. Require at least 25% of sampled interior
  pixels to be usable for a finite match. Use the same rule to score crater
  proposals and original image proposal.
- Skip all crater observations and projected map craters whose bounding
  square overlaps a blank column (with coordinates relative to the original
  camera center). Fully hidden or partially obscured craters contribute
  neither a match nor a miss; the underlying detection probabilities for
  visible craters remain unchanged. Do not import any known camera pose,
  true mask geometry, or geographic label into navigation.
- For an additional detector adaptation, replace blank columns with the
  median of visible image pixels before binomial smoothing and resizing,
  compute contrast percentiles only from valid resized pixels (nearest
  neighbor mask), and fill invalid pixels with neutral DN60. Keep confidence
  threshold, model, size, coordinates, and circle filtering fixed. The C++
  mask also excludes any detected circle crossing an invalid column. This
  preprocessing is deterministic; it is not a retrained or calibrated model.
- Keep the prior candidate count (12 per score), common proposal union,
  0.02 image gate, and calibration unchanged. Use original detected-only,
  detected-plus-missing, and shared reliability scores for visible craters.

## Comparisons and data

Use the previously inspected three aligned Highland/Reiner tiles and new
seed 20270208, four poses per pass direction (24 views). Export the original
16-bit raster and the two deterministic corruption variants from the
[camera stress protocol](fusion-camera-stress-protocol.md). Run both ordinary
and adapted detector on every condition. All methods in this experiment
must navigate the same quantized raster actually delivered to the detector
adapter. Each condition has paired pose truths. Report three fixed variants:
ordinary image/crater fusion using ordinary detections, robust image and
visibility mask using ordinary detections, robust image and visibility mask
using adapted detections. Each variant has the same seven method categories;
report joint pose success, paired gains and losses, median errors and retained
observations. The mask is not an oracle and is not allowed to change the
camera truth. The first exploratory follow-up is a fresh pose sequence in
previously inspected geographic regions; not a new geographic holdout.

Primary descriptive criterion: on the noisy and obscured conditions, the
robust gated detected-only methods should beat ordinary gated detected-only
while not decreasing clean-image success. Report each condition separately;
no threshold tuning after seeing scores. Negative-evidence criterion remains
a strict improvement of gated-all over gated-positive without falling below
image-proposals within the same variant and condition. Do not claim general
robustness or a novel negative-evidence effect unless supported. For additional
geographic transfer only apply the fixed algorithm to the new-site fixture
if independently verified, with no tuning using those poses.

## Frozen geographic-transfer extension

Two previously unscored March 17 tiles (368 and 370) passed the independent
coverage and alignment audit. The fixed new-site baseline is being evaluated;
no new-site scores have been inspected. Apply the exact same three variants
and three raster conditions described above to the 16 new-site views from
seed 20270207. No thresholds, masks, smoothing, detector preprocessing,
calibration or comparators change. Use the original quantized raster for
all new-site variants as in the visibility study, including running both
ordinary and adapted detectors on each corrupted camera frame. Compare the
same per-condition and paired criteria and report site-specific counts.
This tests a new navigation region and includes an upstream detector
training-split caveat; the two tiles are not two independent regions.
