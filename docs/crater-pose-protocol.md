# Milestone 5: crater-pair similarity pose and negative evidence

Predeclared after the image similarity-pose results. The goal is to
separate proposal recall from ranking and test if missing expected craters
improve pose selection over explicit positive-only controls. This is a
development pilot with reused geography; it is not independent validation.
The King pair remains a separate-site transfer diagnostic, already inspected.

Use 96x96 synthetic camera footprints from the same real LROC passes, eight
poses per query direction, seed 20270124; x,y uniform [80,176], roll [-27,27]
degrees and map pixels/camera pixel [.8,1.2]. Evaluate 64 poses. Larger
footprints increase the number of craters; comparisons are within this
experiment, not directly against the earlier 48x48 pixel benchmark.
The observed data are centers and geometric-mean diameters of previously
computed full-tile detector boxes, transformed by the generated pose and
included only if the corresponding circular footprint lies within the
camera (1 px margin). Strip original IDs. No actual detector is rerun on
the transformed patch. The catalog is the mapped crater geometry with
precomputed incidence for the query pass, available for every candidate.

## Proposal and ranking

- For each unordered observation pair with camera distance >=12 px, test
  ordered catalog pairs. Solve the exact two-point orientation-preserving
  similarity transform. Require center [28,228], roll [-37.5,37.5],
  scale [.625,1.375], full camera square inside the 256x256 map, and
  each observed diameter within a factor 1.6 of projected catalog diameter.
- Quantize candidates to a fixed grid of 2 px center, 5 degrees roll,
  .05 scale, then recheck valid footprint. Deduplicate lexicographically
  on grid indices. Do not use ground truth in proposal or scoring.
- Project all catalog circles under each candidate; keep only complete
  circles with a 1 px margin. Match one-to-one greedily by normalized
  squared residual (distance/2 px and log diameter ratio/.25),
  gating center distance <=4 px and diameter ratio [1/1.4,1.4].
- Require at least two matches for a candidate to be scored. A frame
  with no scored candidate is unresolved for all methods.
- Geometry baseline: number of matches with smaller summed residual as
  exact tie break, encoded as matches + 0.5/(1 + summed residual). All likelihood variants use the same matches and
  candidate list. The per-match heuristic is
  log(p/(2*pi*2^2*lambda_camera)) - 0.5*residual, where lambda_camera is
  the training-estimated clutter density per map pixel times scale^2.
  This is a heuristic likelihood ratio: no calibrated diameter clutter
  density or association marginalization. Fitted p uses the original
  catalog diameter in map pixels, not the warped camera diameter,
  because the detector outputs were generated on map tiles.
- Compare geometry, constant positive-only, constant all, size positive-only,
  size all, size+incidence positive-only, size+incidence all, and the same
  conditioned full score marginalizing shared frame reliability with the
  existing fixed broad mixture. Missed expected circles add log(1-p).
  All calibration and clutter reuse only the 456 deduplicated Apollo
  training label/pass observations used before. Latent mode multiplies p by the shared reliability factor,
  exactly as in the real-image replay (Probability validates the result).
  Exact score ties use the lexicographic proposal order.
- Compare a same-size unsigned-gradient full similarity search as an
  independent image-only baseline, using the frozen search parameters
  from milestone 4 (96px input instead of 48). It has no catalog input.

Report all 64 cases, per-pair query detection count, number of scored
proposals, oracle joint-success recall, resolved and joint-success counts,
center/roll/scale error for resolved cases, and latency separately.
Success thresholds match milestone 4. Our desired improvement: conditioned
all must exceed conditioned positive-only by >=5 joint successes, and
improve matched-availability wrong results (50% of 64, if enough resolved)
without harming transfer relative to geometry. Scores are heuristic;
rank by within-method top-two gap, identical ties break by case order.
If fewer than 32 have a defined gap, mark matched availability unavailable.
No tuning after results. Failure is an informative pilot outcome.
