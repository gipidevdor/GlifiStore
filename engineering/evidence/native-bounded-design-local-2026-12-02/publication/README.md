# Immutable publication on native Apple M4

The publication probe compares the accepted source with control
`8313d2e3eea3cd78dfa2559aefedeeca3f20eb91`. Each of the 88 paired
observations verifies the final generation, admitted snapshot value or
saturation error, survival of protected payloads and reclamation after release.

| Distinct protected retirees | Control median ns/op | Candidate median ns/op | Median paired ratio |
| ---: | ---: | ---: | ---: |
| 0 | 118.554 | 114.011 | 1.0020 |
| 1 | 208.660 | 200.471 | 0.9698 |
| 16 | 311.005 | 304.547 | 0.9925 |
| 31 | 643.496 | 637.972 | 0.9967 |
| 32 | 648.059 | 623.693 | 0.9660 |
| 63 | 1692.017 | 1693.507 | 1.0017 |
| 64 | 1655.441 | 1390.269 | 0.8387 |
| 128 | 5523.895 | 3096.557 | 0.5607 |

All 11 pairs improved at both 64 and 128 protected retirees. The ratios
are the medians of the per-pair candidate/control times. The probe times
publication of prepared immutable values without concurrent reader activity.
The [ASan/UBSan result](publication-asan.txt) and
[ThreadSanitizer result](publication-tsan.txt) cover the publication tests,
including concurrent acquisition and the controlled membership crossover.

[Raw pairs](https://github.com/gipidevdor/GlifiStore/blob/b0681f3a5d3562569d510836bbc1f73f1884c6cc/engineering/evidence/native-bounded-design-local-2026-12-02/publication/publication-paired.csv) · [Summary](https://github.com/gipidevdor/GlifiStore/blob/b0681f3a5d3562569d510836bbc1f73f1884c6cc/engineering/evidence/native-bounded-design-local-2026-12-02/publication/publication-summary.txt) ·
[Reproduction](publication-reproduction.txt) · [Source digests](PUBLICATION_SOURCE_SHA256SUMS)
