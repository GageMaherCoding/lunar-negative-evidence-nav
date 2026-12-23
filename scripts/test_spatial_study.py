import unittest
from spatial_study import spatial_damage
from degrade_camera_frames import HEADER, PIXELS


class SpatialStressTests(unittest.TestCase):
    def test_rectangles(self):
        raw=HEADER+PIXELS.pack(*([2000]*9216))
        self.assertEqual(spatial_damage(raw,"frame","original"),raw)
        for name,expected in (("interior",42*48),("double_noise",2*34*36)):
            damaged=spatial_damage(raw,"frame",name)
            self.assertEqual(damaged,spatial_damage(raw,"frame",name))
            pixels=PIXELS.unpack_from(damaged,len(HEADER))
            self.assertEqual(pixels.count(0),expected)
            self.assertTrue(all(any(pixels[y*96+x] for y in range(96)) for x in range(96)))
        self.assertNotEqual(spatial_damage(raw,"frame","interior"),
                            spatial_damage(raw,"other","interior"))

    def test_invalid(self):
        with self.assertRaises(ValueError):
            spatial_damage(b"", "frame", "interior")


if __name__=="__main__":
    unittest.main()
