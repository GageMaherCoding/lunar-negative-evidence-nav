#!/usr/bin/env python3
import csv
import tempfile
import unittest
from pathlib import Path
from degrade_camera_frames import HEADER, PIXELS
from prepare_trajectory import prepare, SCHEDULE
from summarize_trajectory import counts, validate_frame, METHODS


class SequenceTests(unittest.TestCase):
    def test_prepare(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            source, target = root/"raw", root/"damaged"
            source.mkdir()
            raw = HEADER + PIXELS.pack(*([1000]*9216))
            with (source/"sequence.csv").open("w", newline="") as out:
                writer = csv.writer(out)
                writer.writerow(("frame", "pair", "query_side", "trial", "condition"))
                for step, condition in enumerate(SCHEDULE):
                    name = f"tile_a_seq_{step}"
                    writer.writerow((name, "tile", "a", step, condition))
                    (source/f"{name}.pgm").write_bytes(raw)
            prepare(source, target, 1)
            self.assertEqual((target/"tile_a_seq_4.pgm").read_bytes(), HEADER+bytes(PIXELS.size))
            with (target/"frames.csv").open() as handle:
                self.assertEqual(len(list(csv.DictReader(handle))), 8)
            self.assertEqual((target/"tile_a_seq_0.pgm").read_bytes(), raw)
            self.assertNotEqual((target/"tile_a_seq_2.pgm").read_bytes(), raw)
            first = (target/"sequence-raster-provenance.json").read_bytes()
            prepare(source, target, 1)
            self.assertEqual((target/"sequence-raster-provenance.json").read_bytes(), first)
            with self.assertRaises(ValueError):
                prepare(source, target, 2)

    def test_abstention(self):
        row = dict(frame="x", condition="blackout", visible_pixels="0", observed="0",
                   true_x="128", true_y="128", true_roll="0", true_scale="1",
                   measured_dx="3", measured_dy="2", measured_droll="1", measured_dscale="0",
                   source="unavailable", motion_frames="0", output_confidence="",
                   base_probability="", absence_probability="", pred_x="", pred_y="", pred_roll="",
                   pred_scale="", center_error_px="", roll_error_deg="", relative_scale_error="", joint_success="")
        rows = {m: row.copy() for m in METHODS}
        validate_frame(rows, {}, 4)
        self.assertEqual(counts(list(rows.values()))["unavailable"], 5)
        self.assertEqual(counts(list(rows.values()))["wrong"], 0)
        rows["track_base"]["output_confidence"] = ".95"
        with self.assertRaises(ValueError):
            validate_frame(rows, {}, 4)


if __name__ == "__main__":
    unittest.main()
