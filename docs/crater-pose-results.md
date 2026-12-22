# Crater-pair similarity pose: first real-image pilot

See the [frozen protocol](crater-pose-protocol.md). All 64 poses are generated
using seed 20270124 on already inspected LROC tile pairs. The observed circles
are previously computed detector boxes transformed into a 96x96 camera frame,
not detections run on a camera image. All crater rankers receive identical
proposals and associations. The matched-capacity visual baseline uses the same
96x96 camera footprint and the frozen image similarity search.

## Joint pose success

| Method | Apollo 22 opposite sun | Apollo 22 similar sun | Apollo 59 | King transfer | All |
|---|---:|---:|---:|---:|---:|
| Geometry | 14 | 14 | 0 | 15 | 43/64 |
| Constant positive | 13 | 13 | 0 | 15 | 41/64 |
| Constant all | 12 | 11 | 0 | 12 | 35/64 |
| Size positive | 14 | 14 | 0 | 16 | 44/64 |
| Size all | 13 | 13 | 0 | 14 | 40/64 |
| Size + incidence positive | 14 | 14 | 0 | 16 | 44/64 |
| Size + incidence all | 13 | 13 | 0 | 15 | 41/64 |
| Shared latent model | 14 | 14 | 0 | 15 | 43/64 |
| Unsigned gradient image-only | 4 | 15 | 10 | 15 | 44/64 |
| Crater proposal oracle | 16 | 16 | 0 | 16 | 48/64 |

Each pair has 16 queries. Exactly 48 queries have scored crater proposals;
the remaining 16 are from sparse Apollo 59. No crater method resolves those.
On the other three pairs, a joint-correct crater proposal is always present,
but not always ranked first. The median center error among resolved geometric
estimates is **1.17 px**; unsigned-gradient median over all 64 cases is
2.40 px, so these medians have different coverage.

## Negative-evidence hypothesis did not pass

The predeclared aim was at least five additional joint successes versus
conditioned positive-only, lower wrong results at 50% availability and
no transfer degradation versus geometry. The conditioned all method
instead loses three joint successes (44 to 41). At 50% availability
(32/64) it produces four wrong results versus two for conditioned
positive-only. Latent reliability recovers two successes relative to fixed
conditioned all but remains below positive-only. On King, conditioned all
ties geometry at 15/16 but is worse than conditioned positive-only (16/16).
These are heuristic scores; the top-two raw score gap is not a calibrated
probability.

## Complementary modalities

On the hardest opposite-sun Apollo 22 tile, geometric matching improves
14/16 versus 4/16 for the image-only control. On sparse Apollo 59, image
matching retains 10/16 correct poses whereas the crater solver cannot
resolve any. A **posthoc** simple fallback to the image-only result whenever
there is no scored crater proposal produces 53/64 joint successes. This is
a development diagnostic derived from the same pilot, not a validated
hybrid estimator. A new pose sequence and detector-failure stress test
can test it prospectively on the same inspected geography.

Median local optimized crater-pair time was about 2.0 ms across all
queries (including fast unresolved frames); the shared image search
took about 28 ms, computing four image methods even though only
unsigned gradient is reported. Candidate counts vary strongly (median
1,066 on opposite-sun Apollo 22, 3,808.5 on King, zero on Apollo 59).
These are local timing measurements, not production or flight benchmarks.

The calibrated probability model was trained on full-tile detections rather
than transformed camera detections. Crater labels are not exhaustive, circles
approximate bounding boxes, and incidence maps are treated as already known.
The results therefore establish a useful geometric pilot and a negative
ranking result, not flight-level navigation or independent validation.

## Reproduction

```sh
make crater-pose-check
make crater-pose-reproduce
make crater-pose-data-sanitize
```

[Case records](../results/crater-pose-cases.csv) omit wall-clock time;
[summary](../results/crater-pose-summary.json) includes defined coverage,
conditional error medians, proposal recall and matched-availability results.
