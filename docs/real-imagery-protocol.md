# Milestone 1 and 2: repeat-pass map-relative localization

Protocol fixed before running the new localization benchmark (December 21,
2026). The existing crater-detection report was inspected before defining this
protocol, including King Ejecta results. King is therefore a separate-site
transfer pilot, not a completely untouched blind test. The upstream detector
was trained on other King Ejecta study boxes. No claim of flight performance.

## Data

Read the neighboring lunar-crater-illumination project's prepared paired
256 x 256 LROC map-projected I/F rasters, archive coverage masks, geometry
arrays, SomBench annotations, and contrast-only scored detections. Do not modify
that project. Export exact source filenames, hashes, coordinate transforms,
and pass IDs. No new download is required. Raw I/F will be encoded into unsigned
16-bit PGM at scale 65535 with no per-image contrast tuning. This is a
quantization of registered imagery, not a physical sensor simulator.

Apollo 17 tile 22 (opposite and same light directions) and tile 59 are
development. King Ejecta tile 349 is the separate-site transfer pilot. Repeated
map/query views of a single site are not independent geological sites.
For each tile-pair both directions are evaluated, with the same deterministic
16 window origins (x and y in {24,72,120,168}) and 64 x 64 pixels. Candidates
span every 4-pixel translation on the 256 x 256 map including the true grid
origin. Query patches are from the other repeat pass. All candidates and
query patches require full archive coverage; no photometric common-mask
selection or true pose information is used during retrieval. Prior archive
projection provides nominal truth; residual registration uncertainty remains.
Metric distance uses the declared 0.9 m/pixel grid, not native optical resolution.

## Frozen retrieval experiment

Four elementary metrics: normalized intensity correlation, absolute intensity
correlation, gradient-magnitude correlation, and contrast-reversal-tolerant
normalized absolute gradient dot product. Each uses every other pixel (same
stride for every method). The four are evaluated as separate baselines.
Reciprocal rank fusion (sum of 1/(60 + rank), rank starts at 1) is the fifth
baseline. Rank ties use map row then column for reproducibility. Zero-variance
or zero-energy metrics are invalid rather than treated as perfect similarity.

Take the best 8 candidates per metric (including fusion), suppressing points
within 6 pixels of a higher-ranked candidate for that metric; union without
duplication, add fused visual ranks. No label information is used to generate
the shortlist. Report top-1 position error in pixels/meters and fraction within
4 pixels of nominal truth, shortlist recall at the same tolerance, and per-
window candidate search time on identified hardware. Stronger SIFT/ORB and
learned matcher comparisons remain required when dependencies are available.

## Frozen negative-evidence experiment

Use the same shortlist, query window and catalog for all rankers. Use SomBench
complete boxes >=5 pixels in each dimension as the map catalog. Use the
existing contrast-only full-tile detector outputs, filtering at the previous
Apollo-developed confidence threshold 0.662857. Query detections must be fully
contained in the 64x64 window (not re-inferred on crops). All map labels used
for scoring must be fully contained in each candidate window. Expected
incidence is sampled from the archive's pass geometry at the candidate's
catalog coordinates, not measured from the observed query pixels. In a
spacecraft deployment, it would require a DEM, Sun and camera pose model.

Fit on unique Apollo (tile, pass) only: constant detection rate; L2-regularized
logistic model using fixed size feature log2(diameter/10 pixels); and a
size-plus-illumination model additionally using cosine of mean local incidence.
Both logistic models use fixed regularization (1.0 for slopes, not intercept).
Threshold/matching rules and model forms are frozen; no selection on the King
labels. Use greedy one-to-one highest-IoU matching at 0.30, stable tie-breaking,
for training and candidate association. Compare fitted negative-log-likelihood
and Brier on the separate site. Use an estimated clutter rate from unmatched
development detections per image area with a fixed small pseudo-count.

The ranker starts with minus log of the fused visual rank as an explicit
heuristic prior. Each match contributes log(p) + log of 2D Gaussian center
density / clutter density; fixed sigma = max(2 pixels, 0.2 x catalog diameter).
Missed detections contribute log(1-p) for the all-observations ablation.
Unmatched observations represent a common clutter term in this approximation;
associations are fixed geometrically, not optimized per probability model.
Compare pixel-only, constant with/without missed evidence, size-conditioned
with/without missed evidence, and size+illumination with/without missed
evidence. Also compare the size+illumination model with reversed incidence
conditioning as a stress test, not a learned method. Report top-1 error,
success within 4 px, and descriptive risk among the top 25%, 50%, 75%, 100%
by winner/runner-up log-score gap. Match availability rather than compare raw
confidence thresholds. Keep held-site curves descriptive; no threshold fitting.
Test sensitivity to registration uncertainty at 2, 4, 8 and 12 px.

Hypothesis: at comparable availability, illumination-conditioned missed evidence
reduces failed localizations relative to the strongest positive-only ranker and
the size-only all-observations control. The proposed target is 25% relative
failure reduction; a negative result must be reported. Tiny chips, correlated
windows, precomputed whole-tile detector output, approximate associations,
incomplete catalog/false alarm modeling, nominal georeferencing and one
separate-site tile limit conclusions. Avoid extrapolating to the Moon at large.
