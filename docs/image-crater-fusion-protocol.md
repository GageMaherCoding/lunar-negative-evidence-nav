# Image-guided crater navigation: frozen experiment

The preceding geographic experiment found that crater estimates became much
more accurate after map alignment, but still sometimes displaced correct
image estimates. This test asks whether strong photographic agreement can
constrain crater-based corrections, and whether missing craters help within
the resulting set of plausible poses.

## Data and comparators

Use the three already inspected Highland 199/214 and Reiner 401 tiles with
the frozen integer catalog offsets from the geographic alignment audit.
Generate four new 96×96 camera poses in each direction per tile using seed
20270205 (24 views). Run the same cached detector with unchanged preprocessing
and threshold; retain all original observations. In a paired stress condition
retain alternating entries (indices 0, 2, 4, ...) from each detector output,
without altering the photograph. Detector ordering may correlate with score;
this is a deterministic observation-removal stress, not a random camera
failure. No new geographic generalization is claimed. The five development
passes and 456 labeled samples remain unchanged; no holdout fitting.

Use the same center (4 pixels), rotation (7.5 degrees), and relative scale
(12.5%) joint success criterion. Compare:

- `image`: original unsigned-gradient image matcher.
- `positive`, `all`: existing crater-only rankers with image fallback when no
  crater candidate exists.
- `image_proposals`: highest unsigned-gradient similarity in the union of the
  original image pose and the 12 highest crater poses by each of geometry,
  lighting-conditioned detected-only score, and detected-plus-missing score.
  Stable sort by the original candidate ordering breaks ties. Deduplicate
  exact poses and use the same image score at stride 2 for all of them.
- `gated_positive`, `gated_all`, `gated_latent`: same union; admit poses whose
  image score is at most 0.02 below its maximum. Rank admitted poses by the
  respective original crater log score; break ties by higher image score and
  then candidate order. These are heuristic gates, not confidence intervals.
  Score the original image pose even if it has fewer than two matched craters,
  using the same likelihood terms (including missing terms for the all score).
  With no geometric candidates, the image pose is the only choice.

The proposal union and image gate are identical for all three gated methods;
negative evidence changes only the ranking. No fit or threshold search on
these results. Primary comparison: on original detector output, gated_all
must beat gated_positive and at least match image_proposals; also report its
paired gains and losses against original image and both crater-only rankers.
Report the same comparisons for the removal condition, separately, all
individual errors, and candidate counts. Treat any failure as a result. New
camera poses over the same sites are not independent geographic regions.
