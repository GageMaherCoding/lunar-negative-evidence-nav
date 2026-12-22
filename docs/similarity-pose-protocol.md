# Milestone 4: map-relative similarity pose

Predeclared after the translation and reliability experiments. The underlying
real lunar archives have already been inspected. This tests an independently
generated camera transformation benchmark on those real images; it is neither
a new geographic test nor a 6-DoF spacecraft estimator.

Estimate four parameters of a planar similarity transform: map center
(x,y in pixels), image roll (degrees), and map pixels per camera pixel (scale).
Generate 48x48 camera images by bilinear sampling of alternate real
repeat-pass radiance at deterministic poses. Each case is mapped against the
other pass. No true pose enters retrieval. Scale/roll model a facing-down
camera with no perspective tilt, unknown altitude proxy, and no true lens/
terrain camera simulation. Visibility metadata and precomputed detector boxes
are not used in this experiment.

## Protocol

Seed 20270123, eight poses per map/query direction per pair: 64 cases.
Draw center x/y uniformly from [58,198], roll [-27,27] degrees, scale
[0.80,1.20]. Centers remain safely in-bounds; same seeded pose sequence for
each pair/direction. Query render is bilinear; query gradients are calculated
from its sampled intensities. No ground truth is passed to the matcher.

Coarse search center grid 32..224 with spacing 8 pixels, roll grid
{-30,-15,0,15,30}, scale grid {0.75,1.00,1.25}, sample stride 4. A candidate
whose footprint exceeds the map is invalid. Calculate intensity normalized
correlation, gradient-magnitude normalized correlation and normalized unsigned
gradient-vector alignment. Pull map gradients back into camera coordinates
by the inverse pose rotation. All methods receive the same search space.
Retain five separated coarse candidates per method (center separation >8 px
or roll difference >7.5 deg or scale difference >0.15). Refine around retained
hypotheses with center offsets {-4,0,4} on both axes, roll offsets {-7.5,0,7.5}
and scale offsets {-0.125,0,0.125}; use stride 2 and select recomputed best
score across their refinements. This is fixed-budget search, not optimization
on hidden truth. A translation-only unsigned-gradient control searches the
identical center grid with roll 0 and scale 1, then refines translation only.
Tie break by original search order.

Report center error in map pixels (and nominal meter grid), wrapped absolute
roll error, relative scale error, fraction center <=4 px, joint success
center<=4 px, roll<=7.5 deg, relative scale error<=12.5%, and search latency.
The translation-only model cannot represent the unknown roll/scale; that is
an intentional model-capacity baseline alongside strong, same-search
intensity and gradient magnitude controls. Do not tune after seeing outcomes.
No claim of SIFT/ORB baseline or flight-level performance. Future work:
independent geography, full projection/3D DEM, pose uncertainty and
actual per-frame detection.
