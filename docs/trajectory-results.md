# Continuous camera navigation — final experiment

**Question:** Can location estimates survive unreliable or missing camera
frames by using measured changes in position, rotation, and scale between
frames? Does information about missing craters improve this decision?

We generated ten distinct nine-frame paths (90 frames) over real lunar
photographs from five previously studied map tiles. The camera moves across
the terrain and its field of view shrinks, as it might during a descent.
The sequence includes unobstructed frames, one and two digital obstructions,
noise, and a completely blank frame. Relative motion measurements are
simulated by perturbing the known changes between consecutive camera poses.

The [frozen protocol](trajectory-protocol.md) specifies the camera paths,
noise, threshold, comparators and success criteria before evaluation.
No confidence coefficients or thresholds were updated. The detector was run
on the 80 nonblank frames; the ten fully blank frames contain no detector
output rather than simulated crater detections.

## Results

| Method | Correct | Wrong | No estimate |
| --- | ---: | ---: | ---: |
| Raw camera | 58 | 22 | 10 |
| Camera + detected-crater confidence | 43 | 0 | 47 |
| Camera + missing-crater confidence | 45 | 10 | 35 |
| Tracking + detected-crater confidence | **62** | **0** | 28 |
| Tracking + missing-crater confidence | 62 | 12 | 16 |

![Outcomes for all 90 sequence frames](../results/trajectory/trajectory-comparison.png)

The detected-crater tracker met the predefined primary criterion: it returned
four more correct estimates than raw camera navigation, with 22 fewer wrong
outputs. It recovered 19 correct estimates beyond the camera-only confidence
method by carrying forward simulated motion between camera fixes. All 19
motion-only outputs met the fixed joint pose criterion in this test. It did
not return estimates for 28 frames, so 62/62 correct among emitted estimates
must not be mistaken for 90/90 correct across all frames or a guarantee of
future accuracy.

The missing-crater tracker returned the same number of correct estimates but
12 wrong ones, failing the predefined missing-evidence criterion. Ten wrong estimates
came from accepted camera fixes, and two from motion propagation. The model
using missing-crater information was particularly weak on the March Impact
sequences (12 wrong outputs out of 36 frames). This reinforces the earlier
transfer experiments, rather than establishing that missing evidence is
universally harmful.

### Results by camera condition

| Condition | Frames | Raw camera correct / wrong / absent | Detected-crater tracker correct / wrong / absent |
| --- | ---: | ---: | ---: |
| Unaltered | 40 | 33 / 7 / 0 | 28 / 0 / 12 |
| Interior obstruction | 20 | 16 / 4 / 0 | 14 / 0 / 6 |
| Two obstructions + noise | 20 | 9 / 11 / 0 | 13 / 0 / 7 |
| Complete blackout | 10 | 0 / 0 / 10 | 7 / 0 / 3 |

At the blackout frame, seven sequences had correct motion-only estimates;
three gave no estimate. The original photograph was not available to the
estimator on any blackout frame. For example, on March 368 pass A, the
motion-only estimate at frame 5 was 0.124 map pixels from the known center
(about half a meter using that tile's recorded map resolution). In contrast,
Reiner 401 pass B never obtained a confident camera fix in any of the nine
frames, and the tracker correctly withheld all nine outputs rather than
inventing a location.

At the final frame, the detected-crater tracker emitted six correct, zero
wrong and four unavailable estimates. The raw camera emitted six correct
and four wrong. The tracker is not continuously available; confidence-based
refusal is a trade-off.

## Reproduce

With the recorded lunar data and detector outputs included in this repository:

```sh
make trajectory-replay NUMPY_PYTHON=python3
make trajectory-inspector NUMPY_PYTHON=python3
```

The first command reconstructs all sequence rasters, verifies their SHA-256
checksums (including complete blackouts), replays the archived crater detections,
and compares every case row and the summary with the recorded results. The
second additionally assembles an offline interactive explorer from those
verified outputs. Open `build/trajectory-inspector.html` in a browser.

- [Raw results and detector provenance](../results/trajectory/)
- [Machine-readable summary](../results/trajectory/trajectory-summary.json)
- [Sequence generator](../src/trajectory.hpp)
- [Tracking logic](../src/tracking.cpp)
- [Evaluator](../src/trajectory_benchmark.cpp)
- [Regression tests](../tests/tracking_test.cpp)

## What this establishes — and what it does not

The contribution is a documented and reproducible evaluation of visibility,
detector uncertainty, and missing crater evidence for camera-based lunar
localization. Handling unobservable digital pixels and refusing uncertain
camera estimates helped on these particular simulated sequences; a short
motion-only fallback also recovered useful estimates during camera loss.
The original missing-evidence hypothesis did not pass the tests.

The results remain a flat-map simulation, not evidence of successful flight
navigation. The ten paths come from five previously studied tiles rather than
independent new geographic sites, frames within a path are correlated, the
upstream detector's geographic training overlap is not known, and simulated
motion is already expressed in map coordinates. Neither the simulated noise
nor the two-frame cutoff represents a validated spacecraft motion sensor.
A physical extension would need elevation maps, camera optics, inertial
measurements, realistic uncertainty, and independently selected test terrain.
