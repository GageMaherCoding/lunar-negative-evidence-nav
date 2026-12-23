# From blank columns to two-dimensional missing camera regions

The visibility-aware system improved recovery when a full-height digitized
black strip blocked the camera. A real lost-pixel region or obstruction need
not span whole columns. The following experiment freezes a broader mask
rule and tests whether it handles partial-height obstructions.

## Mask and method

Retain the old full-column blank test as a baseline. In the new spatial
mask, additionally mark every pixel belonging to an 8×8 exactly zero-valued
square as unobservable. The union of qualifying squares includes every pixel
in any axis-aligned zero rectangle at least eight pixels wide and tall,
without requiring the experiment's true mask. Smaller isolated zero patches
and single random zeros are not considered obstructions. Any full-height
zero columns are still excluded. This deliberately targets digital missing
areas; it does not identify natural cast shadows or opaque objects with
nonzero intensities. A dark saturated terrain patch can be falsely masked.

Use a summed table of invalid pixels to answer whether an arbitrary
rectangle is fully observable. For crater scoring use the complete
bounding square (both raster coordinates) of each projected or observed
circle, rounded outwards as before. For the gradient matcher use the full
5×5 neighborhood (clipped at the image boundary); retain all earlier
smoothing, search grid, support cutoff, and gate. Maintain the prior
full-column behavior exactly when spatial masking isn't requested.

The spatially adapted detector uses the same inferred spatial mask to
fill invalid pixels with the median of valid pixels, smooth, resize and
normalize contrast on valid resized pixels, and set invalid pixels to
neutral 60, as before. Its model weights and confidence threshold are
unchanged. Both implementations must agree on the mask for an identical
raster. No truth pose, known corruption region, or detection labels enter
navigation.

## Frozen experiment

Generate four new poses per pass direction at the three Highland/Reiner
and two March 17 Impact tiles, seed 20270209 (24 and 16 poses respectively).
These locations have all been inspected previously. This is fresh-pose
testing, not a new geographic holdout. All navigation variants receive
the identical quantized camera raster. Three paired conditions:

1. Original: unchanged raster.
2. Interior block: exact zero rectangle 42×48 pixels (width × height),
   top-left x uniformly chosen from integers 8..46, y 8..40, using the
   Python random generator seeded with the first eight bytes of the
   SHA-256 digest of frame name plus ":spatial".
3. Noise and two blocks: previous fixed additive-noise recipe, followed
   by two exact-zero rectangles 34×36: first with x 4..12, y 4..48;
   second with x 50..58, y 4..48. Use the same seed rule as condition
   two, independently reset for this condition.

The three fixed pipelines are (a) previous visibility-aware navigation
and column-adapted detector, (b) spatial visibility with those exact same
detector outputs, (c) spatial visibility with the spatially adapted
detector. All seven navigation method types are compared. Use the same
four pose success bounds (position error ≤ 4 px, rotation ≤ 7.5 degrees,
relative scale ≤ 12.5%). Record the per-view spatial mask sizes, retained
circle counts, all score and pose rows. Report paired correctness gains
and losses relative to the previous column-adapted pipeline in each
study and condition, also descriptively pooled across regions.

Primary comparison: the spatially adapted pipeline's gated detected-only
method versus the column-adapted pipeline's same method should improve
both corrupt-condition success counts across the 40 fresh poses, without
reducing clean success. Report results even if this does not hold, plus
the isolated navigation-only spatial-mask comparison. As before,
negative evidence is superior only if gated detected+missing strictly
beats detected-only, without falling below image+proposals within the
same condition/pipeline. Do not tune the mask or condition parameters
after seeing success counts.
