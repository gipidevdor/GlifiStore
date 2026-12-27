# Explicit physical maintenance after consolidation

Three independent alternating pairs per size use the same byte-copied predecessor seed, on an admitted Darwin filesystem. A 30-BIGINT HYBRID table is consolidated and two additional committed catalog generations advance the retained predecessor horizon. The prior arm checkpoints a settled seed. The candidate invokes explicit sparse maintenance including checkpoint, both checked graph walks, the submitted native ranges and the final full barrier. The prior observation controls setup and idle physical space. It performs no equivalent physical-space release.

| Live rows | Logical MiB | Prior allocated MiB | Candidate allocated before → after MiB | Actual allocated saving MiB | Submitted pages | Candidate wall ms | Candidate CPU ms | Candidate peak RSS MiB |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 128 | 1.000 | 1.000 | 1.000 → 0.750 | 0.250 | 16 | 7.254 | 0.456 | 6.188 |
| 10,000 | 3.766 | 3.766 | 3.766 → 1.922 | 1.844 | 118 | 9.550 | 1.556 | 6.219 |
| 100,000 | 33.031 | 33.031 | 33.031 → 16.719 | 16.312 | 1,044 | 23.061 | 13.780 | 6.219 |
| 999,999 | 325.969 | 325.969 | 325.969 → 164.891 | 161.078 | 10,309 | 154.719 | 145.182 | 6.266 |

At 999,999 rows, the median reduction in descriptor-attributed allocated bytes is 49.4% with per-pair saving 161.078–161.078 MiB. The native count includes already sparse addresses on a repeated request. Logical file length and durable allocation authority remain unchanged. Actual retained filesystem snapshots, clones and device allocation can change the physical benefit.

The independent population verifies every typed cell and both marker fields in separately reopened processes before and after each trial. The native candidate rejects a retained old snapshot while preserving the old and current exact values. A fresh seed has canonical nonzero images at the submitted coordinates. Both 16-KiB anchors and every unchanged image retain their exact bytes. Every changed whole page reads as zero, the exact changed count equals the submitted count, and the WAL is empty. Within each scale the full seed digest is identical across arms and the final digest is stable per arm. Physical allocation comes from Darwin st_blocks times 512 bytes, independently of the unchanged logical extent. Process counters cover the single maintenance boundary in each fresh process. Peak RSS is that process high water. It excludes the separate setup and exact-check processes.

[Raw records](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/sparse-release-raw.jsonl) · [Paired summary](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/sparse-release-summary.csv) · [Environment](sparse-release-environment.json) · [Commands](sparse-release-commands.jsonl) · [Build identity](sparse-release-build-identity.json) · [Probe](sparse-release-probe.cpp) · [Reproduction](sparse-release-reproduction.md).
