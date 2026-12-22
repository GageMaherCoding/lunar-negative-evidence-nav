# Native detector scale vs resized detector input

See the [predeclared protocol](native-scale-protocol.md). We rendered
32 new poses (seed 20270128) and ran the same locally cached NASA–IBM
crater detector twice on each frame. Provenance hashes confirm identical
camera I/F rasters and identical model/config, threshold, target DN and
software settings. The native variant places the original 96x96 pixels
inside a 256x256 neutral-padded canvas. The resized adapter stretches
96x96 to 256x256. No detector weights or scoring parameters were tuned.

| Outcome | Resized | Native padded |
|---|---:|---:|
| Median observed circles | 21.5 | 2 |
| Crater proposal oracle | 24/32 | 16/32 |
| Crater proposal availability | 32/32 | 19/32 |
| Image only | 27/32 | 27/32 |
| Geometry fallback | 20/32 | 17/32 |
| Conditioned positive fallback | 21/32 | 20/32 |
| Conditioned all fallback | 24/32 | 18/32 |
| Nominal count veto | 21/32 | 23/32 |
| Latent count veto | 21/32 | 20/32 |

The native adapter **fails both predeclared targets**: conditioned
positive fallback loses one correct pose relative to resized and
seven relative to image-only. It greatly reduces observed detections
but also loses eight joint-correct candidate proposals. The nominal
count veto switches six native-adapter cases and recovers three net
joint successes, though it remains four below image-only. The latent
veto never triggers. The nominal veto does not trigger on resized inputs.

The sparse Apollo 59 tile has 0/8 joint-correct crater proposals under
either adapter. Resized creates candidates in every case; native padding
only creates one, restoring four joint-correct image fallback results
versus zero for resized. In contrast, native padding hurts the two
Apollo 22 cases and drops true candidate recall to 4/8 for each pair.
King has eight joint-correct oracle candidates under both.

For comparison, the archived full-tile box diagnostic has median five
observations, 24/32 oracle candidates, 25/32 conditioned positive
fallback and 27/32 nominal veto. It is not actual detector inference
on these camera frames.

This is evidence that the choice of detector input geometry substantially
changes the failure mode. Padding also changes global context, so it
does not isolate pure scale. Neither adapter validates the system under
real camera acquisition, and neither is ready for flight. The next
important model change is calibration on true frame detector outputs
with appropriately scaled crater size and clutter density, followed
by independent geography.

## Reproduction and visual inspection

```sh
make scale-export
../lunar-crater-illumination/.venv/bin/python scripts/infer_frame_detections.py \
  build/scale-resized --model-project ../lunar-crater-illumination
../lunar-crater-illumination/.venv/bin/python scripts/infer_frame_detections.py \
  build/scale-native --model-project ../lunar-crater-illumination --native-pad
make scale-evaluate
```

Recorded-circle reproduction does not need the neural checkpoint:
```sh
make scale-replay scale-data-sanitize
make full-inspector
open build/repeat/full-inspector.html
```

[Resized observations](../results/native-scale/resized/frame-observations.csv),
[native observations](../results/native-scale/native/frame-observations.csv),
[paired summary](../results/native-scale/scale-summary.json). Both variants
also include individual cases and provenance metadata in their result
directories. The full inspector overlays the actual retained detector
circles on the corresponding display camera patch and compares all
recorded earlier results. Its selection logic was checked on 4,160 rows
with a DOM stub, not verified in a real browser.
