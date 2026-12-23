#!/usr/bin/env python3
"""Small deterministic checks of holdout transforms and matched comparisons."""
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np

from prepare_geographic_holdout import contrast_chip, integrate_grid
from summarize_frame_detector import geographic_pairs, paired_comparison

class LinearScene:
    resolution_m = .7

    def sample_band(self, band, x, y):
        assert band == 3
        return 2 * x[None, :] + 3 * y[:, None] + 7

# Integrating a linear field over a symmetric cell preserves its center
# value at both the original sub-1.2 m scale and coarser holdout scales.
x = np.array([100., 104., 108.])
y = np.array([200., 196.])
for spacing in (1.1, 2.7, 4.0234375):
    expected = 2*x[None,:] + 3*y[:,None] + 7
    np.testing.assert_allclose(integrate_grid(LinearScene(), 3, x, y, spacing), expected)

ramp = np.arange(101.).reshape(101, 1)
chip = contrast_chip(ramp)
assert chip.dtype == np.uint8 and chip[10, 0] == 46 and chip[90, 0] == 75
try:
    contrast_chip(np.ones((8, 8)))
except ValueError:
    pass
else:
    raise AssertionError("Constant image must be rejected")

with TemporaryDirectory() as folder:
    manifest = Path(folder) / "manifest.tsv"
    manifest.write_text("controlled\tdevelopment\t22\ta\tb\t.9\n"
                        "holdout_a\ttransfer\t199\ta\tb\t1.1\n"
                        "holdout_b\ttransfer\t369\ta\tb\t4.0\n")
    assert geographic_pairs(manifest) == {"holdout_a": 1.1, "holdout_b": 4.0}
    manifest.write_text("holdout_a\tdevelopment\t199\ta\tb\t1.1\n")
    try:
        geographic_pairs(manifest)
    except ValueError:
        pass
    else:
        raise AssertionError("Development tile must not be labeled holdout")

def row(trial, success):
    return dict(pair="holdout_a", query_side="a", trial=str(trial), joint_success=str(success))
before = [row(1, 0), row(2, 1), row(3, 1)]
after = [row(1, 1), row(2, 0), row(3, 1)]
assert paired_comparison(after, before) == {"gained": 1, "lost": 1}
try:
    paired_comparison(after[:-1], before)
except ValueError:
    pass
else:
    raise AssertionError("Unpaired comparison accepted")
print("Geographic holdout integration and paired-comparison checks passed.")
