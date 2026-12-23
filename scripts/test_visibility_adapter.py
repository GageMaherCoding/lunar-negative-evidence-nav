#!/usr/bin/env python3
import unittest
import numpy as np
from infer_frame_detections import visibility_adapted_chip, spatial_mask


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

    def test_spatial_mask(self):
        frame=np.tile(np.linspace(.1,.8,96,dtype=np.float32),(96,1))
        frame[12:32,20:48]=0
        frame[60:67,70:90]=0 # seven pixels high, below the fixed rule
        frame[0,0]=0
        valid=spatial_mask(frame)
        expected=np.ones((96,96),dtype=bool)
        expected[12:32,20:48]=False
        np.testing.assert_array_equal(valid,expected)
        self.assertEqual(visibility_adapted_chip(frame,True)[1],96*96-20*28)
        self.assertEqual(visibility_adapted_chip(frame)[1],96)

    def test_spatial_equals_column_on_full_strip(self):
        frame=np.tile(np.linspace(.1,.8,96,dtype=np.float32),(96,1))
        frame[:,32:64]=0
        column,n=visibility_adapted_chip(frame)
        spatial,pixels=visibility_adapted_chip(frame,True)
        self.assertEqual(pixels,n*96)
        np.testing.assert_array_equal(column,spatial)

    def test_blank_and_constant(self):
        for value in (0,.4):
            with self.assertRaises(ValueError):
                visibility_adapted_chip(np.full((96,96),value,dtype=np.float32))

    def test_nonzero_column(self):
        frame=np.tile(np.linspace(.1,.8,96,dtype=np.float32),(96,1))
        frame[:-1,10]=0
        self.assertEqual(visibility_adapted_chip(frame)[1],96)


if __name__=="__main__":unittest.main()
