#!/usr/bin/env python3
import unittest
import numpy as np
from infer_frame_detections import visibility_adapted_chip


class VisibilityAdapterTests(unittest.TestCase):
    def test_blank_columns_neutral(self):
        frame=np.tile(np.linspace(.1,.8,96,dtype=np.float32),(96,1))
        frame[:,32:64]=0
        chip,visible=visibility_adapted_chip(frame)
        self.assertEqual(visible,64)
        self.assertEqual(chip.shape,(256,256))
        self.assertEqual(chip.dtype,np.uint8)
        self.assertTrue(np.all(chip[:,86:170]==60))
        self.assertGreater(np.ptp(chip[:,:80]),0)
        self.assertTrue(np.array_equal(chip,visibility_adapted_chip(frame)[0]))

    def test_blank_and_constant(self):
        for value in (0,.4):
            with self.assertRaises(ValueError):
                visibility_adapted_chip(np.full((96,96),value,dtype=np.float32))

    def test_nonzero_column(self):
        frame=np.tile(np.linspace(.1,.8,96,dtype=np.float32),(96,1))
        frame[:-1,10]=0
        self.assertEqual(visibility_adapted_chip(frame)[1],96)


if __name__=="__main__":unittest.main()
