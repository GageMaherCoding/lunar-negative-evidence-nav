# Lunar negative-evidence navigation

A C++20 research prototype investigating whether an optical navigation system can
use the *absence* of expected lunar landmarks to distinguish ambiguous locations.

## Research question

Can illumination-conditioned detection probabilities improve terrain-relative
localization, compared with positive-only matching and a constant-probability
missed-detection model, without increasing the risk of confidently incorrect
localization at matched availability?

The proposed contribution is a detector reliability model conditioned on solar
illumination, geometry and sensor state, integrated with probabilistic
localization. Crater-based navigation and negative observations are not new
independently; the novelty of that specific combination needs a literature
review and external evaluation.

## First milestone: isolate the scoring hypothesis

This implementation is a **synthetic, discrete candidate-ranking experiment**,
not an image matcher, trained ML model, pose estimator or actual spacecraft
navigation system. Four hypotheses each predict 12 disjoint projected observation
slots; the first four contain common crater positions. Remaining slots may
contain craters or background. Visibility is a scalar proxy, not ray-traced
illumination. Ground-truth association is deliberately simplified to isolate the
effect of detection and nondetection. No orbital imagery is used yet.

For a candidate with detection probability p in a slot, a detected landmark
contributes log(p); a missed landmark contributes log(1-p). In the positive-only
ablation misses contribute nothing. Background slots have a nonzero false-alarm
probability. The simulator's observation curve differs from the scoring model.
The likelihood assumes conditional independence; real detector errors may be
correlated. Each method receives the same candidate set and frame.

### Build and verify

Requires Clang with C++20 and Make; no external C++ dependencies.

```sh
make check
open docs/walkthrough.html  # macOS: opens the annotated, measured experiment
```

`make check` compiles with warnings as errors, runs deterministic scoring checks,
runs both the scorer and experiment under address and undefined-behavior
sanitizers, and writes `build/results.json` plus the local walkthrough data.
GitHub Actions runs the same checks on Ubuntu. See
[the experiment specification](docs/experiment.md) for exact assumptions and
limitations.

### Results (seed 20261221, 10,000 simulated scenes per condition)

| Method | Nominal unique correct | Low exposure unique correct | Reversed visibility unique correct |
|---|---:|---:|---:|
| Constant, detections only | 32.14% | 10.00% | 32.14% |
| Constant, all observations | 62.53% | 33.50% | 62.53% |
| Conditioned, detections only | 64.99% | 34.00% | 40.64% |
| Conditioned, all observations | 78.89% | 44.55% | 42.66% |

Ties are unresolved. Conditioned all-observation scoring increases nominal
unique-correct rankings by 13.90 percentage points over conditioned
positive-only. At the same heuristic 0.90 normalized-score threshold, however,
coverage rises from 23.23% to 41.70% and wrong-accepted cases per all trials
rise from 0.99% to 1.83%. This is not a matched-coverage safety comparison.
Low exposure and reversed visibility produce worse calibration; the method
should not be considered validated. These are generated scenes and a single
seed, not empirical evidence of lunar navigation performance.

## Milestones 1–2: real repeat-pass images

Implemented four C++ image-similarity methods and rank fusion on 128
real LROC map-registered windows, with complete near-correct shortlist recall.
On opposite-sun Apollo 17 tile 22, unsigned gradient alignment was correct
within 4 pixels on 30/32 windows versus 5/32 for ordinary intensity NCC.

The C++ detectability calibration uses 456 unique development-pass label
observations; it improves the separate-site Brier score from 0.1811 (size)
to 0.1744 (size+incidence). The missed-evidence ranker, however, did **not**
beat its positive-only ablation or the strongest image baseline. See
[retrieval](docs/retrieval-results.md), [ranking](docs/ranking-results.md),
and the [frozen protocol](docs/real-imagery-protocol.md). These are translation-
only repeat-image results, not flight navigation. All following changes to
the method must treat these inspected tiles as development data.

```sh
../lunar-crater-illumination/.venv/bin/python scripts/export_repeat_pairs.py ../lunar-crater-illumination data
make repeat-check
```

## Milestone 3: reliability-aware negative evidence

Added a shared latent frame reliability model that marginalizes over
possible common detection degradation. In a new 20,000-trial synthetic
mixed-exposure condition, it reduced incorrect rankings at 50% matched
availability from 2,869 to 2,549 (11.15% relative; below the predeclared
20% goal), with 0.325 percentage-point loss of nominal accuracy. A real-
imagery diagnostic recovered three Apollo windows versus fixed all-
observation scoring but did not beat the strongest geometric baseline.
See [protocol](docs/reliability-protocol.md) and [results](docs/reliability-results.md).

Generate the interactive real-image results and source walkthrough:

```sh
make inspector
open build/repeat/inspector.html   # open the generated self-contained file
```

## Milestone 4: unknown camera roll and scale

A four-parameter C++ similarity-pose search estimates the center, roll,
and scale of a synthetically transformed alternate-pass LROC query.
Unsigned gradient recovers 27/64 joint poses (intensity NCC 26/64;
gradient magnitude 17/64; translation only 1/64). All methods fail on
the hardest opposite-sun Apollo 22 pair. A same-pass posthoc control
recovers 56/64 with intensity NCC, so the difficulty is not solely
geometric. See the [frozen protocol](docs/similarity-pose-protocol.md)
and [results and limitations](docs/similarity-pose-results.md).

```sh
make pose-check
make pose-reproduce
make pose-inspector
open build/repeat/pose-inspector.html  # macOS
```

## Milestone 5: crater geometry under unknown pose

A C++ two-crater proposal engine with one-to-one circle association
recovers 14/16 joint poses on opposite-sun Apollo 22 versus 4/16 for the
same-size unsigned-gradient baseline. Sparse Apollo 59 produces no
valid crater candidates. Conditioned negative evidence again fails to
improve its matched positive-only control (41/64 versus 44/64).
A posthoc no-candidate fallback to image matching gives 53/64 joint
successes, motivating a future prospective hybrid test. See the
[protocol](docs/crater-pose-protocol.md) and [results](docs/crater-pose-results.md).

```sh
make crater-pose-check
make crater-pose-reproduce
make crater-pose-data-sanitize
```

## Milestone 6: missed-crater consistency for hybrid fallback

On 128 new pose draws over the same inspected geography, a predeclared
nominal missed-count veto improves conditioned positive-first fallback
from 71 to 81 correct under 50% detector retention, and 44 to 54 under
retention plus synthetic clutter. Neither beats the image-only control
at 89/128 in degraded conditions. The latent veto never triggers.
The image-only branch is unaffected by these detector-only faults.
See [protocol](docs/hybrid-stress-protocol.md) and
[results](docs/hybrid-stress-results.md). Inspect the actual raster
footprints and recorded fallback decisions:

```sh
make hybrid-inspector
open build/repeat/hybrid-inspector.html  # macOS
```

## Milestone 7: actual per-frame crater inference

We ran the cached NASA–IBM detector on 32 C++-rendered camera
images, resizing 96 px to the detector's expected 256 px input.
Actual-frame observations increase the median circle count from 5
to 22 but decrease conditioned positive-fallback joint success from
26/32 to 19/32; image-only scores 25/32. This exposes a likely input
scale/catalog mismatch requiring more study. See the
[protocol](docs/frame-detector-protocol.md) and
[results](docs/frame-detector-results.md). Reproduce the frozen C++
circle replay without running the neural checkpoint:

```sh
make frame-reproduce
make frame-data-sanitize
```

## Milestone 8: native-scale detector ablation

The same model processes 32 new rendered frames with either resized
or native-padded inputs. Native padding reduces median observations
from 21.5 to 2 but reduces crater oracle recall from 24/32 to 16/32.
It fails the preregistered joint-success improvement target.
The nominal count veto helps the native variant (20 to 23 correct)
but still trails image-only (27). See [protocol](docs/native-scale-protocol.md)
and [results](docs/native-scale-results.md).

The full visual inspector includes actual detector-circle overlays,
all measured pose results and failure navigation:

```sh
make full-inspector
open build/repeat/full-inspector.html  # macOS
```

## Milestone 9: calibration on real detector outputs

Fitting detectability on actually inferred frame detections improves
conditioned Brier scores on new pose draws from 0.2376 to 0.2161 on
Apollo and 0.2127 to 0.1987 on King. But all-observation localization
loses seven joint successes (22/32 to 15/32) relative to conditioned
positive-only, despite identical proposals and associations. The
probabilistic model needs more than better marginal calibration to
solve the association and catalog mismatch. See
[protocol](docs/frame-calibration-protocol.md) and
[results](docs/frame-calibration-results.md).

## Work ahead

1. Acquire new LROC maps from previously unseen sites, with complete
   coverage, matched detector-scale labels and frozen site-level splits.
   The four existing tiles are no longer suitable for a new held-out
   geographic claim. Reproduction and source product hashes are in
   the results directory.
2. Evaluate actual camera detector inputs at appropriate ground sampling
   distance and compare against stronger geometric feature matchers
   (SIFT/ORB, calibrated 2D-3D correspondence), not just our fixed grid.
   Calibrate probabilities and clutter on separate camera training data.
3. Investigate association uncertainty, spatially varying clutter,
   censored catalog entries and shared reliability. Test whether a
   calibrated missing-landmark veto can reduce false confident
   localization at matched availability on external sites.
4. Build calibrated camera projection using a lunar DEM, then evaluate
   full 6-DoF pose and inertial fusion in independent simulated descent
   sequences. Do not describe current planar estimates as flight pose.
5. Benchmark compiler/runtime performance, memory and uncertainty under
   unseen sensor faults. A validated negative-evidence contribution,
   rather than simply more code, is the research objective.

Prior work:
- [JPL Terrain Relative Navigation](https://robotics.jpl.nasa.gov/what-we-do/flight-projects/mars-2020-rover/terrain-relative-navigation/)
- [Lunar Crater Identification in Digital Images (2021)](https://doi.org/10.1007/s40295-021-00287-8)
- [Lunar polar landing, shadow-aware navigation (2026)](https://doi.org/10.1016/j.cja.2026.104149)
- [Negative information in feature-based SLAM](https://doi.org/10.1177/02783649231215095)
