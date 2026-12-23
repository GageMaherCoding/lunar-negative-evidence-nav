#!/usr/bin/env python3
import unittest
from degrade_camera_frames import degrade, HEADER, PIXELS, SIZE


class CameraStressTest(unittest.TestCase):
    def setUp(self):
        self.pixels = list(range(SIZE*SIZE))
        self.raw = HEADER + PIXELS.pack(*self.pixels)

    def test_noise(self):
        data = degrade(self.raw, "frame", "noise")
        self.assertEqual(data, degrade(self.raw, "frame", "noise"))
        self.assertNotEqual(data, degrade(self.raw, "another_frame", "noise"))
        self.assertNotEqual(data, self.raw)
        noisy = PIXELS.unpack_from(data, len(HEADER))
        amplitude = ((len(self.pixels)-1)*9//10-(len(self.pixels)-1)//10)//2
        self.assertTrue(all(abs(a-b) <= amplitude for a,b in zip(noisy, self.pixels)))

    def test_occlusion(self):
        result = PIXELS.unpack_from(degrade(self.raw, "frame", "occlusion"), len(HEADER))
        self.assertTrue(all(v == (0 if 32 <= i%SIZE < 64 else self.pixels[i]) for i,v in enumerate(result)))

    def test_invalid(self):
        with self.assertRaises(ValueError):
            degrade(self.raw[:-1], "frame", "noise")
        with self.assertRaises(ValueError):
            degrade(self.raw, "frame", "unplanned")


if __name__ == "__main__":
    unittest.main()
