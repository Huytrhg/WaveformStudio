# OPT-2.3b - Dual Decoder Promotion & Standby Stabilization acceptance

Date: 2026-12-01 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted runtime: 9d7c58606682754b54093022f56306b9f300ee89
Previous development HEAD: 940d78173e895bc41f03f1fba62fb980725008c8 (documentation only relative to accepted runtime)
Earlier accepted transport runtime: fc7ebe863180fb0f2db87015a3598084a8870456
Prior verified indexed Proxy runtime: 2acfefe63a79ccf211d71069c15bc81c186d131c
Partial promotion runtime: 5480e948c5588413f92e9af2610a7d0208ba2779
Status: ACCEPTED for user-reported scope; full OPT-2.3 and OPT-2 remain open.

## Direct user confirmation

"Tôi đã kiểm tra thành công cả 3 mục Standby Decoder Stabilization. Hãy nghiệm thu Dual Decoder Promotion và cập nhật tài liệu GitHub."

Checklist selected in the preceding response: 3/3.

| Targeted retest | User result |
|---|---|
| Two clips with a large overlap: smooth, correct scene, no clearly audible audio interruption at the cut | PASS |
| Small overlap and adjoining clips remain smooth | PASS |
| Seek, Scrubbing and Pause/Resume remain working well | PASS |

Earlier promotion feedback at 5480e94: six-item checklist nearly complete,
small overlaps smooth and correct, large overlaps stuttered before the
correct scene. The subsequent targeted retest closes that reported
remaining issue. Prior user-confirmed rendering, animation, Source Preview
and Save/Load results are retained as reported; do not represent them as
newly rerun comprehensive tests at 9d7c586.

## Accepted architecture and evidence

The indexed disk-backed JPEG Proxy remains unchanged. Standby preparation
distinguishes exact image availability from a paused, verified decoder.
The strict promotion predicate remains unchanged. Queue Pause outside
videoFrameChanged, sample exact decoder clock and sink identity across a
60ms quiet window, and permit at most two paused corrective seeks with a
700ms per-attempt wait and 2600ms overall stabilization budget. Existing
3000ms lookahead and 1200ms acquisition deadline remain.
Successful promotion preserves active Media and bounded audio-sink
continuity; failed or unprepared promotion retains safe fallback.

The earlier reported failure was at timelineMs=15025, targetMs=11578:
exact frame [11544867,11578234)us found at 526ms, but standby later
reported playerMs=11711 and sink PTS=11778433us. Strict rejection
and reopening caused primary image-ready at waitMs=381. The fix is
described in OPT2_3_STANDBY_STABILIZATION.md. No new trace accompanied
the final acceptance, so do not claim a measured reduction from 381ms,
zero fallback, new switchMs statistics, a measured A/V drift bound, or
universal gapless/frame-exact playback.

Historical implementation tests: pure C++17 policy, 250050 checks PASS
optimized and ASan/UBSan, exact policy/test blob identities documented
in OPT2_3_STANDBY_STABILIZATION.md. These were not rerun for this
docs-only acceptance. User's Windows functional confirmation is the
basis of this milestone. Assistant environment still has no Qt/Windows
application execution evidence.

## Baseline and next scope

9d7c586 is now the latest accepted runtime and recommended rollback
for subsequent OPT-2 work. Keep the previous accepted commits and
delivery snapshots intact. The existing four-file overlay
https://github.com/Huytrhg/WaveformStudio/archive/d78efb4e409bfc39a5c1a20d5bc1809862d21a67.zip
is unchanged and is only for overlay onto 5480e94; do not merge delivery
branches. No new runtime ZIP or rebuild is needed for this acceptance.

OPT-2.3a: indexed Preview Seek and Scrubbing user-confirmed smooth after
Proxy ready. OPT-2.3b: accepted.
OPT-2.3c: current verified-promotion bounded audio continuity is retained;
review the need for independent project/audio clock using actual residual
drift/interruptions before proposing changes. No independent-clock
implementation is implied by this acceptance.
Automatic Proxy preparation at import and a visible progress/status
indicator remain open. OPT-2.3d final validation and remaining OPT-2
Preview/Export consistency exit criteria remain open.
Do not repeat already accepted checklists just to register this result.
No code changes or next implementation are authorized by this request.

Acceptance changes only documentation. Compare the new Git tree with
the prior HEAD and accepted runtime to verify runtime/build/test blobs
unchanged before moving the development ref.
