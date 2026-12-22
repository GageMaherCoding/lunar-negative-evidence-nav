# Milestone 8: detector input-scale ablation

Predeclared after the actual-frame inference pilot. The goal is to test
whether preserving native sampled pixel scale improves localization
compared to the 96-to-256 interpolation adapter. Use four new poses
per pair/direction (32 camera frames), same 96x96 camera geometry,
seed 20270128. Terrain geography remains inspected.

For each identical 96x96 camera raster run two detector inputs with
the same checkpoint, fixed threshold 0.662857, and contrast target
[46,75] DN at the 10th/90th percentiles:
- Resize: use the existing 96-to-256 bilinear resize and contrast match.
- Native-pad: contrast match the native 96x96 camera image; center it
  on a 256x256 canvas filled with fixed 60 DN (the original calibration
  fill value). No pixel-scale change. Retain model boxes exclusively
  inside the native 96x96 pixel-edge rectangle [80,176]^2, convert
  their centers to camera-centered coordinates and apply the same
  complete-circle margin rule. The artificial padding can affect
  detector context; the comparison does not isolate scale perfectly.

All pose scoring, calibration, and candidate filtering remain unchanged.
Report retained circles, number of scored proposals, joint-correct
proposal recall, image-only, geometry-first, conditioned positive-first,
conditioned all-first, nominal and latent veto hybrid success for each
input adapter. Also report the archived-box diagnostic, common to both.
Desired native-scale outcome: positive-first fallback improves over
resize by >=4 joint successes and does not trail image-only by more than
two joint successes. No target threshold tuning, no input-specific
model fitting, and no new geography claim. If the padded adapter
fails, both approaches remain diagnostic, not production-ready.
