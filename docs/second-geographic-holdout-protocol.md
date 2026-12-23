# Second geographic test: fixed site and archive selection

The image/crater fusion method (commit `1dc2421`) improved joint camera-pose
success on the previously inspected Highland and Reiner tiles, but that is
not proof of geographic generalization. Freeze that exact seven-method
comparison, its 12 proposals per crater score, 0.02 image gate, detector
configuration, and five development passes (456 samples) for this new test.
No tuning on the new sites is permitted. Mark incomplete acquisition as
such; do not substitute after viewing navigation performance.

## Data

Use standard 256×256 chips from the pinned SomBench validation split
(revision `79419eb3486b2dd9ad09a283802e0bb8d75c767d`), specifically the sole
standard validation tile in each region not previously scored by navigation:

| Tile | Region | Source pass | Pixel spacing |
| --- | --- | --- | --- |
| 3 | Apollo 15 S-IVB impact (E009S3481) | M1308402325L | 4.0234375 m |
| 371 | March 17 impact (E207N3357) | M1139065512L | 4.0234375 m |

These sites are independent of navigation development, not necessarily the
pretrained detector's training or validation data. The earlier March 17 test
tile 369 failed imagery acquisition before any navigation score. Tile 371 is
a distinct validation tile. The source pass is mandatory as pass A to give
one independently verified photograph per pair. Find pass B using metadata
only: require opposite signed incidence, phase 15–65 degrees, emission at
most 30 degrees; prioritize closest absolute incidence to A, then low
emission, then pass ID, within 15 candidates. Before sampling pixels, require
header map projection to match A and the full chip with a six-label-pixel
margin to lie inside its raster. Try candidates in that order until one has
complete finite reflectance and incidence coverage. Report all rejected IDs
and reasons. Transport failures abort acquisition, rather than silently
selecting a different observation. No score- or detector-driven selection.

Both source and repeat pass must have full finite coverage on the nominal
chip grid. Verify source reflectance against its published label-source
raster (Pearson correlation >= 0.95); use the previous integration-cell
sampling convention for repeat imagery, and source reflectance and incidence
sampled at source-grid centers. Independently audit label-to-raster shifts
using the frozen checkerboard block gradient audit from the first geographic
test (`audit_geographic_registration.py`). For a source raster already
aligned, retain zero offset if the frozen audit does not validate a shift;
for repeat imagery, require the audit to verify a nonzero shift or the held-out
zero-shift median to be within 0.01 of the independently best shift. If
alignment cannot be verified, record it as an acquisition failure; do not
search for more passes based on alignment scores. Both raw and corrected
catalogs are retained. The source and repeat raster are not modified by the
integer catalog correction; per-box incidence remains the same approximation
as the previous geographic test. Preserve the original development data.

## Evaluation

Use new seed 20270207, four poses per pass direction, same 96×96 flat-map
renderer, exact actual detector inference with fixed confidence threshold and
resizing. Use only the acquired verified new tiles (eight poses per tile).
Compare original image, crater-only detected/all, photographic proposal
selection, and the three gated variants. Keep the established thresholds
(4 map pixels, 7.5 degrees rotation, 12.5% relative scale error) and report
paired errors in pixels and meters at each tile's resolution; do not confuse
these with physical flight accuracy. The same pose draws are used at every
tile. Also run the pre-existing alternating-removal stress condition.
Primary question: does the frozen gated detected-only method outperform the
original image matcher? Secondary negative-evidence criterion: gated-all
must outperform gated-positive and at least match image-proposals. Report
failures and incomplete acquisition. No new-site performance is used to
alter fusion or align catalogs. A separate robust-image study may be tested
on these sites only if its method is frozen before these measurements.

## Acquisition-only amendment

The first attempt found zero-valued no-data pixels in the March validation
reference; Apollo 15 acquisition timed out. No new-site navigation scores
were produced. Retry the original Apollo 15 validation tile. Also acquire
March standard train tiles 368 and 370, the two lowest tile IDs in that
region's train split, and include every verified tile. Their labels could
have been used by the upstream detector, so only navigation (not detector)
generalization is under test. The source products are M1127284564L and
M1277909539L respectively. Retain all original coverage/alignment rules and
record incomplete acquisition. No site selection after navigation scoring.
