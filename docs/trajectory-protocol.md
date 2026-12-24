# Continuous navigation experiment — frozen protocol

This is a new sequence test on previously studied geography, not a new
geographic holdout or a physical descent simulator. All choices below are fixed
before inspecting the sequence results.

## Data and camera path

- Use the five aligned transfer tiles (Highland 199/214, Reiner 401, March 368/370)
  and both directions of the repeated orbital photography: ten sequences.
- Each sequence has nine 96×96 camera frames. Starting coordinates are
  independently uniform on [116,140] map pixels, roll on [-12,12] degrees,
  and scale on [1.14,1.18] map pixels per camera pixel.
- Each frame moves 2.5–3.5 pixels in each map axis (independent signs),
  changes roll by a fixed signed 0.75–1.25 degrees, and decreases scale by .04.
  This approximates a camera moving closer to terrain on a flat map.
- Use portable mt19937_64 draws via synthetic::unit, seed 20270211 + 10 ×
  tile ID + (0 for A, 1 for B); motion noise uses the same seed + 100000.
- Conditions in order: original, original, interior, double_noise, blackout,
  double_noise, interior, original, original. Use the existing deterministic
  spatial damage generator with the frame name as its key. Blackout is an
  entirely zero raster. Infer the actual mask from the image; suppress detector
  execution only when no pixel is observable.

## Simulated motion measurements

The measured change from the preceding frame is true relative motion plus
fixed bias (+.20 px x, -.15 px y, +.15 degrees roll, +.002 scale) and independent
uniform perturbations of ±.8 px per axis, ±.5 degrees roll, ±.006 scale.
The first frame has no relative motion. These are synthetic map-coordinate
measurements, not measurements of a real spacecraft or an inertial sensor.
Only measured changes and camera estimates are passed to the tracker; the true
pose is used for rendering and evaluation, not tracking.

## Comparators

Use the existing spatially adapted crater detector, visible-gradient image
search, detected-only fused selection (image gate .02), and the two previously
fitted confidence models. No refitting or threshold changes.

1. Raw vision: emit the detected-only fused camera estimate when a camera
   frame has observable pixels; otherwise abstain.
2. Base confidence: emit that same pose only if the detection-based confidence
   model predicts at least .8.
3. Absence confidence: same, using the model with missing-crater features.
4. Base tracker: accept the base confidence camera estimate; on rejection or
   blackout, advance the last estimate by the measured motion, up to two
   consecutive frames. If no prior estimate exists or the propagation limit
   is exceeded, abstain. Reset on the next accepted camera estimate.
5. Absence tracker: same, using the absence model.

A propagated pose is always labelled motion-only (not verified by the camera),
does not inherit a visual confidence value, and is not emitted if the predicted
scale is nonpositive or its camera footprint leaves the map. Availability,
source and joint pose correctness are separate fields.

## Evaluation

Use the previously fixed joint success criterion (center error ≤4 map pixels,
roll error ≤7.5°, relative scale error ≤12.5%). Report correct, wrong and
unavailable counts out of all 90 frames, including by condition and geography;
report final-frame correctness, blackout outcomes, and motion-only outcomes.
Primary success criterion: base tracking provides more correct outputs than
raw vision, no more wrong outputs than raw vision, and more available outputs
than base confidence alone. Missing evidence is useful in this sequence
comparison only if absence tracking improves correct outputs over base tracking
without increasing wrong outputs. Retain results regardless of outcome.
No statistical independence is assumed between frames of a sequence.
