# Lunar negative-evidence navigation

**Can craters that a camera cannot see help a spacecraft determine where it is on the Moon?**

A camera-based navigation system compares visible terrain with a known map.
If we expect a crater but cannot find it, perhaps our estimated location is
wrong. Or perhaps shadows, camera damage, or limitations of the detector
prevent us from seeing it. This project investigates how to distinguish
those situations. **Our experiments found that accounting for camera
visibility and uncertainty helped navigation, but using missing craters as
additional evidence did not reliably improve it.**

We use real photographs from the Lunar Reconnaissance Orbiter Camera (LROC)
to generate camera views taken from different positions, orientations, and
image conditions. The resulting system is a research prototype that
estimates location on a flat lunar map, not a flight-tested spacecraft
navigation system.

## How it works

1. **Compare the photograph to the map.** Find possible locations by
   comparing brightness changes, which are less sensitive to changing
   sunlight than raw brightness.
2. **Find geometric matches.** Locate detected craters on the map using
   their relative positions and sizes. Keep estimates that also agree
   with the photograph.
3. **Predict what should be visible.** Estimate the chance of detecting
   mapped craters based on crater size and sunlight angle. Ignore regions
   of the image identified as unusable.
4. **Compare detected and missing evidence.** Test whether giving weight to
   craters that should have been seen but were not detected helps choose or
   reject a location.
5. **Track the camera between photographs.** Use a trusted camera estimate
   when available; otherwise advance the last location using simulated motion
   for at most two frames, then report that the location is unknown.

A **camera pose** includes the position, rotation, and scale (how much
terrain appears in the photograph). A pose counts as correct when those
three errors are at most 4 map pixels, 7.5 degrees, and 12.5%, respectively.

## What we found

![Correct, wrong and unavailable navigation estimates over ten simulated camera sequences](results/trajectory/trajectory-comparison.png)

- **Tracking improved the number of correct estimates without increasing
  wrong outputs.** Across ten simulated paths (90 frames), the detected-crater
  tracker returned 62 correct, none wrong and 28 unavailable, compared with
  58 correct, 22 wrong and 10 unavailable for raw camera navigation.
  Seven of ten complete camera blackouts received a correct motion-only
  estimate. [Continuous navigation study](docs/trajectory-results.md)
- **Partial camera obstructions are handled explicitly.** On 40 fresh
  views across five study tiles, identifying blocked regions and adapting the
  detector recovered 30/40 poses with an interior obstruction (previously
  3/40) and 16/40 with two obstructions and noise (previously 2/40).
  Unaltered-image success stayed 37/40. [Spatial mask study](docs/spatial-visibility-results.md)
- **Image and crater information work better together.** On two previously
  unused March 17 Impact tiles, the combined method recovered 13/16 poses
  versus 8/16 using image matching alone.
- **The original hypothesis remains unproven.** Adding missing-crater
  information to the confidence model accepted more wrong estimates on
  previously unseen generated camera views. The same pattern continued
  in the sequence experiment: the missing-crater tracker returned
  62 correct and 12 wrong estimates.
  [Single-frame confidence study](docs/calibrated-confidence-results.md)
- **Map alignment matters.** Correcting independently measured shifts
  between crater coordinates and lunar photos improved crater-based
  navigation from 0/24 to 20/24 on fresh views of Highland and Reiner Gamma.
  Image matching alone recovered 22/24.

These experiments reuse underlying camera poses across conditions. The
March tiles are new to the navigation algorithm, but may have been used
to train the upstream crater detector. They do not establish general
spacecraft navigation performance.

[March transfer results](docs/second-geographic-holdout-results.md) ·
[Camera damage results](docs/second-geographic-visibility-results.md) ·
[Confidence comparison](docs/pose-confidence-results.md) ·
[Map alignment study](docs/geographic-holdout-results.md)

## See it in action

The offline sequence explorer shows real lunar terrain, the generated camera
view, known and estimated camera paths, and the moments when vision is
trusted, motion is used alone, or the system withholds a location. Replay
any of the ten sequences or compare the two tracking strategies.

With the repository cloned, a compiler, Make, Python with NumPy, and
Node.js available:

```sh
make trajectory-inspector NUMPY_PYTHON=python3
open build/trajectory-inspector.html  # macOS
```

On another operating system, open the generated HTML in your browser.
The supplied data files and recorded detector outputs mean this does not
require downloading the neural-network model or lunar photographs.
For a detailed single-frame comparison, run
`make spatial-inspector NUMPY_PYTHON=python3` instead.

## Reproduce the research

The navigation engine is written in C++20 using standard-library types.
Python prepares lunar images and runs a pretrained crater detector; the
core tests do not require the detector.

```sh
make check
```

This builds with compiler warnings treated as errors and runs deterministic
tests, memory-safety checks, and reproducible simulated experiments.
GitHub Actions runs the same checks on Ubuntu.

| Command | What it measures |
| --- | --- |
| `make geographic-replay` | Navigation at previously unused regions |
| `make geographic-fresh-replay NUMPY_PYTHON=python3` | Effect of independently aligning crater maps |
| `make second-geographic-replay NUMPY_PYTHON=python3` | Transfer to March 17 Impact |
| `make visibility-replay NUMPY_PYTHON=python3` | Navigation with noisy and obstructed images |
| `make second-visibility-replay NUMPY_PYTHON=python3` | Robustness transfer to March 17 Impact |
| `make spatial-replay NUMPY_PYTHON=python3` | Spatial masks for partial-height obstructions |
| `make pose-confidence-replay` | Missing evidence as a confidence signal |
| `make calibrated-confidence-replay NUMPY_PYTHON=python3` | Fit and transfer a single-frame trust estimate |
| `make trajectory-replay NUMPY_PYTHON=python3` | Track a moving camera through obstructions and blackout |

For the earliest repeat-pass image experiments, prepare the larger data
set with the companion [lunar crater illumination project](https://github.com/GageMaherCoding/lunar-crater-illumination)
in a sibling directory:

```sh
../lunar-crater-illumination/.venv/bin/python scripts/export_repeat_pairs.py ../lunar-crater-illumination data
make repeat-check
```

[Full research history](docs/research-history.md) documents the earlier
experiments, including failed hypotheses. The [results directory](results/)
contains measured cases, model coefficients, data provenance, and fixed
replay fixtures. Each experiment report links its protocol (the rules
recorded before measuring results), raw results, and reproduction steps.

## Code map

| Path | Responsibility |
| --- | --- |
| [src/pose.cpp](src/pose.cpp) | Estimate candidate camera locations, rotations and scale from photographs |
| [src/crater_pose.cpp](src/crater_pose.cpp) | Generate candidates from crater geometry and score detected/missing craters |
| [src/fusion.cpp](src/fusion.cpp) | Choose between the image and crater estimates |
| [include/lunar/visibility.hpp](include/lunar/visibility.hpp) | Identify unusable portions of a digital camera frame |
| [scripts/infer_frame_detections.py](scripts/infer_frame_detections.py) | Prepare camera images and run or replay the crater detector |
| [src/confidence.cpp](src/confidence.cpp) | Predict confidence from a pose’s image and crater scores |
| [src/tracking.cpp](src/tracking.cpp) | Carry a trusted location forward briefly when vision is unavailable |
| [tests/](tests/) | Deterministic checks of the navigation methods |

## Limitations and next steps

- Evaluate more lunar regions and imagery held out from detector training.
- Handle real sensor noise, natural shadows, arbitrary obstacles, and
  uncertain crater associations instead of relying on digital zero pixels.
- Validate camera confidence on independently collected imagery. One Reiner
  sequence never achieved a confident fix, and tracking remained unavailable.
- Add lunar elevation, a physical camera model, and realistic motion sensor
  measurements for a three-dimensional descent simulation. Our current
  tracker uses simulated relative motion in map coordinates.
- Compare the method with stronger published navigation approaches and
  validate its novel contribution. Negative evidence and crater-based
  navigation are not new research areas by themselves.

**Related research:** [JPL Terrain Relative Navigation](https://robotics.jpl.nasa.gov/what-we-do/flight-projects/mars-2020-rover/terrain-relative-navigation/) ·
[Lunar Crater Identification in Digital Images](https://doi.org/10.1007/s40295-021-00287-8) ·
[Negative information in feature-based SLAM](https://doi.org/10.1177/02783649231215095)
