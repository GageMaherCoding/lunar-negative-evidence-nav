# Milestone 1: real lunar repeat-pass retrieval

Tested on 128 windows (32 per pair: 16 in each map/query direction).
This is **translation-only map-relative localization on archived,
already map-projected imagery**, not landing-navigation performance.
See the frozen [protocol](real-imagery-protocol.md), [provenance](../results/data-provenance.json)
and [case-level results](../results/retrieval-cases.csv).

| Pair | Intensity NCC | Absolute NCC | Gradient-magnitude NCC | Unsigned gradient | Rank fusion | Shortlist recall |
|---|---:|---:|---:|---:|---:|---:|
| Apollo 17 tile 22, opposite sun | 5/32 | 3/32 | 29/32 | 30/32 | 13/32 | 32/32 |
| Apollo 17 tile 22, same direction | 32/32 | 32/32 | 32/32 | 32/32 | 32/32 | 32/32 |
| Apollo 17 tile 59, opposite sun | 11/32 | 8/32 | 30/32 | 24/32 | 19/32 | 32/32 |
| King Ejecta tile 349, transfer | 32/32 | 32/32 | 32/32 | 32/32 | 32/32 | 32/32 |

Counts represent the top candidate within 4 map pixels (3.6 m nominal).
The list includes the nominal correct neighborhood for every window.

Polarity-insensitive gradient alignment is much more effective than basic
image intensity correlation under opposite illumination on the two Apollo
tiles. Rank fusion performs worse than the best individual method; combining
weak correlated scores can harm ranking. King is not a discriminating
transfer test: all methods are already at the ceiling. Based on the frozen
protocol, continue with the planned landmark comparison and explicitly
compare against the better gradient baselines. A ceiling on King prevents
evidence of a transferable improvement in this pilot. More challenging,
geographically separate imagery and actual pose estimation are needed.

The all-metric shortlist search took about 3.7–3.8 ms median per window
on the local ARM64 machine in this small, highly bounded grid search.
Timing is not a claim about on-board hardware or large-map processing.
See [summary](../results/retrieval-summary.json) for per-pair timing and
errors. The 16 overlapping windows per pass direction are correlated; do
not treat these counts as independent geological sites. Truth is the nominal
archive map grid, subject to residual alignment error and original optical
resolution.

## Reproduce

From the repository:

```sh
../lunar-crater-illumination/.venv/bin/python scripts/export_repeat_pairs.py ../lunar-crater-illumination data
make retrieval
python3 scripts/summarize_retrieval.py build/repeat/retrieval.csv build/repeat/summary.json
```

The compiled C++ localizer reads the raw I/F PGM files exported by the
adapter. The data adapter and reporting script are intentionally outside
the C++ scoring core. Data bytes are not committed; hashes and origin
metadata are retained.
