# Milestone 7: run detection on rendered camera frames

Predeclared after the hybrid stress pilot. This addresses the use of
transformed full-tile detector boxes in all previous pose experiments.
Use seed 20270127, 4 new poses per map/query direction in the four
inspected pairs (32 distinct camera frames), same 96x96 viewing geometry
and truth distribution. Reuse the frozen C++ candidate scoring and
fallback policies; no detector fine-tuning, threshold selection or
external imagery claims.

Export each 96x96 C++-rendered I/F camera raster as 16-bit PGM. The
existing NASA–IBM NAC crater detector expects 256x256 grayscale uint8.
Resize each camera raster to 256x256 using bilinear interpolation, then
linearly match its 10th/90th percentile intensity to [46,75] DN (the
previous controlled study's stored calibration), round and clamp to
[0,255]. This upsampling is a deliberate input-size adapter, not new
optical detail and not native detector scale. Run the cached checkpoint
with the existing normalization and fixed confidence threshold 0.662857.
Convert detector edge-coordinate box centers and geometric-mean diameters
to 96px camera coordinates; discard invalid or truncated boxes and
circles whose footprint crosses the existing 1px margin.
Use no truth or catalog identity in inference or estimation.

Compare paired observations:
- Archived: earlier approach of transforming full-tile detector boxes.
- Frame: actual detector inference on the synthetically warped camera
  raster. Both use the same underlying real lunar source image.

Compare image only, geometry fallback, conditioned positive fallback,
conditioned all fallback, nominal count veto and latent count veto.
Shared map calibration (fit on the existing 456 Apollo sample labels)
remains unchanged: probabilities may be miscalibrated on upsampled
camera inputs. Report per-side observation count, candidate oracle recall,
joint-success count, candidate availability, and veto reasons.
Desired targets: actual-frame crater proposal recall >=20/32, and
actual-frame positive fallback >=3 more joint successes than image-only;
nominal veto must not lose more than one joint success versus positive
fallback. This is a small pilot of inference on synthetic camera views
of inspected imagery: not true onboard data or new geography.
