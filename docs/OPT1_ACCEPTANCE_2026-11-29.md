# OPT-1 acceptance record - 2026-11-29

## Decision and scope

Accept OPT-1 as the working baseline and proceed to OPT-2 source auditing.
This is a scoped development milestone, not a release/stress certification.
The user reported all three export trials successful after applying the hotfix.
The assistant has not independently run that Windows build or the original media.

Baseline before hotfix: 1b6ccf1b1bb37b60346335de52263823c7622dbf.
Published hotfix: fb9ed0131afaeeb5756cbb5fe1c4d84d52f5a74f.
Branch: feature/b4.3.3-gaussian-glow-filled.
Resolution/rate: 1920x1080 at 30 fps; 855 scheduled frames.
Runtime reported by the user: Qt 6.12.0.
Transport: bounded loopback TCP, 256 KiB Qt read-buffer limit.

## User-reported measurements

| Metric | CPU libx264 medium | CPU libx264 veryfast | Intel QSV |
|---|---:|---:|---:|
| Total seconds | 44.61 | 44.62 | 44.12 |
| Overall fps | 19.17 | 19.16 | 19.38 |
| Real-time speed | 0.64x | 0.64x | 0.65x |
| Probe seconds | 0.12 | 0.07 | 0.07 |
| Audio decode seconds | 0.09 | 0.10 | 0.09 |
| Mix seconds | 0.14 | 0.14 | 0.14 |
| Render/encode seconds | 43.92 | 44.15 | 43.70 |
| Finalize/verify seconds | 0.32 | 0.15 | 0.10 |
| Save seconds | 0.01 | 0.01 | 0.01 |
| Decode/read ms per frame | 14.323 | 17.413 | 17.830 |
| FFT/read ms per frame | 1.348 | 1.387 | 1.595 |
| Compose ms per frame | 24.660 | 22.712 | 22.595 |
| Encoder pipe ms per frame | 7.845 | 7.031 | 6.600 |
| Direct frames | 0 / 855 | 0 / 855 | 0 / 855 |
| Held frames | 4 | 4 | 4 |

Earlier QSV result: 63.45 seconds, 13.47 fps. Compared with the new 44.12-second
QSV run, elapsed time is 19.33 seconds (about 30.5%) lower, assuming the same
workload/settings. This is an observation across reports, not a controlled
benchmark or proof that one mechanism accounts for the entire improvement.

Cancel was explicitly reported working in the earlier test report. The latest
message reports all tests successful but does not separately time a post-hotfix
cancellation. Keep Cancel in subsequent regression checks; do not invent a
separate measured post-hotfix cancellation result.

## What this acceptance establishes

- The reported partial-raw-frame blocker no longer occurs in these three trials.
- CPU medium, CPU veryfast and Intel QSV all provide successful export results.
- The profiling and transport/runtime identification are present in the logs.
- The tested hotfix is now the shared source baseline on GitHub.

## What it does not establish

- Preview/Export visual or temporal equivalence: this is the purpose of OPT-2.
- A speed guarantee, real-time export, or GPU compositing: OPT-3 remains separate.
- Long-project RAM/cache behavior or exhaustive failures: OPT-4/OPT-5 remain open.
- Direct-frame bypass coverage: all three reported runs had zero direct frames.
- The precise cause of the old failure on Qt 6.12.0. The original hypothesis
  examined Qt 6.8.3 Windows code; the user's actual runtime is different.
  A successful transport workaround is not a version-specific root-cause proof.
- Bit-exact output equivalence between lossy CPU and QSV H.264 encoders.

## Archive integrity and historical tests

The nine files from the hotfix ZIP were published without modifying their bytes.
The provided SHA256SUMS.txt verifies the eight other files; Git blob SHA checks
also cover the manifest itself. Historical Linux protocol tests are recorded in
TEST_RESULTS_CPU_H264.txt. They are not Qt/Windows application tests.

The dated record here supersedes the original package's pre-publication status.
No new C++ or Windows runtime tests are claimed by this documentation update.
