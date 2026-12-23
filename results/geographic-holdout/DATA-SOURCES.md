# Data used in the replay fixture

The fixture contains only small derived 256 × 256 calibrated intensity
rasters (PGM), filtered crater catalog coordinates and detector boxes
(TSV), the pair manifest and acquisition provenance. It is not the original
image archive or the pretrained model weights. It makes the recorded
navigation experiment repeatable without a network connection or ML
inference runtime.

- **Lunar Reconnaissance Orbiter Camera (LROC)** imagery: NASA/GSFC/Arizona
  State University. The images were acquired through the
  [NASA Planetary Data System reduced-data archive](https://pds.nasa.gov/ds-view/pds/viewBundle.jsp?identifier=urn:nasa:pds:lro-l-lroc-5-rdr&version=3.0).
  The [LROC terms and citation policy](https://www.lroc.im-ldi.com/about/terms)
  identify PDS-released products as public domain. The PGM files are
  resampled and quantized crops; they are not official PDS products.
- **SOMBench NAC crater annotations**: NASA–IBM AI4Science, expert-labeled
  craters. [Pinned dataset revision and citation](https://huggingface.co/datasets/nasa-ibm-ai4science/Sombench-NAC-Crater-Detection/tree/79419eb3486b2dd9ad09a283802e0bb8d75c767d),
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The TSV catalogs
  filter incomplete/small boxes and add sampled local incidence. The small
  reference NPY rasters in the alignment results are unmodified tiles from
  the same dataset under the same license.
- **Crater detector**: released
  [NASA–IBM lunar foundation model Faster R-CNN detector](https://huggingface.co/nasa-ibm-ai4science/Crater-Detection-NASA-IBM-Lunar-Foundation-Model).
  Recorded outputs use the fixed confidence cutoff 0.662857. The model
  itself is not bundled.
- [Earlier development-source provenance](../data-provenance.json),
  [geographic-source provenance](data-provenance.json),
  [fixture member SHA-256 digests](fixture-sha256.json).

This independent research project is not affiliated with or endorsed by
NASA, IBM, ASU or LROC.
