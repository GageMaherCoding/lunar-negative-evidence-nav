# Exploratory follow-up: audit registration to the crater-label map

This diagnostic is motivated by the already-inspected geographic holdout:
the crater rankers failed even when plausible poses existed, Highland
estimates often showed a consistent horizontal error, and none of the six
repeat images passed the earlier local landmark verification. Do not describe
this follow-up on the same sites as an independent confirmation of improvement.

**Question:** Are repeat-pass rasters displaced relative to the actual source
of the annotated crater catalog? A good match between two repeat images does
not establish alignment with a third, label-source image.

Use the pinned 256×256 SomBench label-source raster for each verified test
tile. It was previously checked against the exact source PDS product, but is
not the generated camera truth or output of a crater detector. Compare each
of the six archived alternate rasters to this reference.

Compute central-difference gradients (no contrast adjustment). Test integer
offsets -12..12 pixels in both directions with the normalized absolute
gradient dot product: sum(abs(g_ref dot g_alt)) divided by the square root
of both summed squared gradient magnitudes. On a 4×4 grid of 48×48 interior
blocks (origins 24, 76, 128, 180), use eight checkerboard blocks to select
the shift maximizing the median score, and the other eight to validate it.
Use the same 2-pixel sample stride for all offsets. Score only interior
pixels; ties prefer smaller Euclidean displacement, then row then column.
Validate a proposed shift only if (1) the held-out block median score
improves by at least 0.01 over zero shift, (2) at least 6/8 held-out blocks
favor it over zero, and (3) the independently maximizing held-out shift is
within 2 pixels. Zero shift is retained when confidence criteria fail. Report
both the selected and independently estimated shifts and score changes,
including failures; this is a limited translational audit, not full relative
georeferencing.

For a verified shift (reference coordinate x corresponds to alternate
coordinate x+dx), make a separate copy of the geographic replay and translate
the corresponding catalog boxes into the alternate image coordinates,
dropping boxes outside the chip. Leave the stored per-box incidence unchanged
to isolate catalog geometry; this approximation is not improved calibration.
Only alter transfer catalogs, never development data. Keep all recorded
camera frames, image estimates, detector observations, thresholds and scoring
algorithms exactly the same. Repeat the paired primary comparisons and count
individual center, roll and scale successes. The resulting comparison is an
exploratory registration intervention on the same data, not a blind validation.
The original nominal-projection results remain unchanged.

## Fresh camera-pose follow-up (frozen after the diagnostic)
Freeze the independently estimated integer shifts from the preceding
image-only audit, not a fitted shift from any known camera pose. Use new
seed 20270204 with the same three verified tiles, four poses per direction,
and newly inferred camera-frame detections. On this fixed new pose sequence,
compare unshifted and shifted catalog geometry as above, keeping all other
inputs identical. Primary descriptive criterion: after correction, the
all-observation method must improve over the positive-only method and at
least match image-only joint success. Report gains and losses in matched
trials and per-site results; do not change the shifts or score thresholds.
These are fresh sampled camera views of already inspected regions, not a
new independent geographic holdout. 
