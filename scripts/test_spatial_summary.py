import unittest
from summarize_spatial import check_masks


class MaskAgreementTest(unittest.TestCase):
    def test_cross_language_mask_agreement(self):
        counts={"column":{"pose":9216},"spatial":{"pose":7200},"adapted":{"pose":7200}}
        column={"pose":dict(visible_columns=96,pgm_sha256="raster",chip_sha256="column")}
        adapted={"pose":dict(visible_pixels=7200,pgm_sha256="raster",chip_sha256="spatial")}
        check_masks(counts,column,adapted)
        counts["adapted"]["pose"]=7199
        with self.assertRaises(ValueError):
            check_masks(counts,column,adapted)
        counts["adapted"]["pose"]=7200
        adapted["pose"]["pgm_sha256"]="other"
        with self.assertRaises(ValueError):
            check_masks(counts,column,adapted)

    def test_equal_mask_requires_identical_chip(self):
        counts={v:{"pose":9216} for v in ("column","spatial","adapted")}
        c={"pose":dict(visible_columns=96,pgm_sha256="raster",chip_sha256="a")}
        a={"pose":dict(visible_pixels=9216,pgm_sha256="raster",chip_sha256="b")}
        with self.assertRaises(ValueError):
            check_masks(counts,c,a)
        a["pose"]["chip_sha256"]="a"
        check_masks(counts,c,a)


if __name__=="__main__":
    unittest.main()
