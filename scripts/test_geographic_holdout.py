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

from audit_geographic_registration import choose, score_offsets, shift_catalog

# The source offset is known independently of crater measurements, including
# under a complete brightness reversal. Zero shift must stay zero.
rng = np.random.default_rng(73)
reference = rng.normal(size=(256, 256))
alternate = -np.roll(reference,shift=(-4, 3),axis=(0,1))
fit = choose(score_offsets(reference, alternate))
assert fit["verified"] and fit["applied_xy"] == (3, -4), fit
fit = choose(score_offsets(reference, reference))
assert fit["applied_xy"] == (0,0), fit
with TemporaryDirectory() as folder:
    catalog=Path(folder)/"catalog.tsv"
    catalog.write_text("1\t10\t20\t30\t40\t55\n2\t250\t20\t256\t40\t55\n")
    assert shift_catalog(catalog,(3,-4))==1
    assert catalog.read_text()=="1\t13.0\t16.0\t33.0\t36.0\t55\n"
print("Geographic registration checks passed.")

from geographic_fixture import pack, restore
from compare_geographic_registration import compare, KEY
with TemporaryDirectory() as folder:
    root=Path(folder)
    data=root/"data"
    (data/"holdout_a").mkdir(parents=True)
    (data/"manifest.tsv").write_text("holdout_a\ttransfer\t199\ta\tb\t1.1\n")
    (data/"holdout-provenance.json").write_text("{}\n")
    from geographic_fixture import FILES
    for file in FILES:
        (data/"holdout_a"/file).write_bytes(file.encode())
    archive=root/"fixture.zip"
    hashes=root/"hashes.json"
    pack(data,archive,hashes)
    restore(archive,hashes,root/"restored")
    assert (root/"restored"/"holdout_a"/"a.pgm").read_bytes()==b"a.pgm"
    hashes.write_text(hashes.read_text().replace('"manifest.tsv": "','"manifest.tsv": "0'))
    try:
        restore(archive,hashes,root/"invalid")
    except ValueError:
        pass
    else:
        raise AssertionError("Invalid fixture digest accepted")
    assert not (root/"invalid").exists()

row={"pair":"holdout_a","query_side":"a","trial":"0","observation_source":"frame",
     "method":"image","split":"transfer","true_x":"1","true_y":"2","true_roll":"0",
     "true_scale":"1","observed":"3","pred_x":"1","pred_y":"2","pred_roll":"0",
     "pred_scale":"1","center_error_px":"0","roll_error_deg":"0","relative_scale_error":"0","joint_success":"1"}
key=tuple(row[k] for k in KEY)
assert compare({key:row},{key:row})["image"]["corrected"]==1
try:
    compare({key:row},{key:{**row,"pred_x":"3"}})
except ValueError:
    pass
else:
    raise AssertionError("Image-only output changed during catalog test")
print("Fixture checksums and fixed trial comparison verified.")
