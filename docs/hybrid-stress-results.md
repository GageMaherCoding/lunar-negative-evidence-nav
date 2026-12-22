# Prospective detector-failure stress pilot

See the [frozen protocol](hybrid-stress-protocol.md). New seed 20270125
generates 128 planar poses on the four previously inspected image pairs.
Each pose has three detector conditions. The actual raster is unchanged
in the two synthetic detector-failure conditions; this is not a study of
image corruption. All methods always return a pose, whether from craters
or the image-only fallback.

| Method | Nominal | 50% detection retention | Retention + 3 false circles |
|---|---:|---:|---:|
| Image only | 89/128 | 89/128 | 89/128 |
| Geometry-first fallback | 100/128 | 75/128 | 43/128 |
| Conditioned positive-first fallback | 102/128 | 71/128 | 44/128 |
| Conditioned all-first fallback | 98/128 | 53/128 | 31/128 |
| Latent all-first fallback | 99/128 | 60/128 | 37/128 |
| Nominal missed-count veto | **103/128** | **81/128** | **54/128** |
| Latent missed-count veto | 102/128 | 71/128 | 44/128 |

Crater proposal availability is 96, 77 and 104 cases, respectively.
Oracle joint-correct crater candidate counts are 95, 73 and 74.
The large rise in availability relative to oracle under clutter
demonstrates why "has a candidate" is not a reliable fallback gate.

## Predeclared criteria and interpretation

- Simple geometry fallback meets the nominal target (+11 vs image-only)
  but fails both stress targets (-14 and -46). It is not robust.
- Negative-evidence **nominal missed-count veto** passes the stated
  comparison to positive-first: +1 in nominal, +10 in thinned
  and +10 in thinned-plus-clutter, thus +20 combined stress successes
  versus the target of at least +5. Helpful versus harmful vetoes:
  1 vs 0, 12 vs 2, and 12 vs 2; four, 37 and 28 total vetoes.
- The broad latent count-tail veto never triggers on this benchmark.
  Its behavior is identical to the positive-first fallback. It does
  not pass the criterion.
- Both vetoes still lose to image-only under detector degradation. The
  image-only control was intentionally unaffected by detector faults;
  this test cannot establish robustness when the image sensor degrades.

This is evidence that using a miss-consistency statistic as a fallback
gate can be more useful on this pilot than summing missed-detection
penalties into every candidate score. It does not establish novel
literature-level results, flight reliability, or generalization to new
geometry. In particular, the model uses full-tile pretrained detector
boxes transformed into the camera view, the tail assumes conditional
independence and the candidate is selected with the same observations.

A representative median local optimized run took approximately 30 ms for
the shared four-method image search, 1.3 ms for crater candidate search,
and 0.003 ms for the count gate, across all three conditions. The hybrid
benchmark intentionally computes both modalities regardless of chosen
source; these component timings are not an end-to-end flight budget.

## Reproduce

```sh
make hybrid-check
make hybrid-reproduce
make hybrid-data-sanitize
make hybrid-inspector
node scripts/test_pose_inspector.mjs build/repeat/hybrid-inspector.html
open build/repeat/hybrid-inspector.html  # macOS
```

[Case records](../results/hybrid-cases.csv) and
[summary](../results/hybrid-summary.json) remove non-deterministic clocks.
The validator checks all method/condition keys, actual geometry errors,
identical image choices across detector modes, the exact 3-clutter
addition, fallback rule and selected estimates. Both optimized replay and
address/undefined-behavior sanitizer outputs were byte-identical after
removing timing. The inspector passed a software-level selection smoke
test over all 3,200 result rows; the actual browser display has not
been verified here.
