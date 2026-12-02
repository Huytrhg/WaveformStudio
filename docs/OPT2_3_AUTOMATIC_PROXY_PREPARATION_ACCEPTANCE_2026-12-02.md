# OPT-2.3 — Automatic Proxy Preparation & Status acceptance

Date: 2026-12-02 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted runtime: 0dfcfb18f33de3f8c9486b19854c01c9a17a938f
Previous accepted rollback: 47f8466bce01e963e3ed8b9729582a4067692ddb
Pre-acceptance docs HEAD: 48dcb787725fbc0528b924f83737c73421452649
Status: ACCEPTED for the reported Windows checklist; OPT-2.3d authorized.

## Decision

User explicitly confirms: "tôi đồng ý nghiệm thu và chuyển sang OPT-2.3d — Final Validation."

The accepted implementation integrates automatic idle preparation and status
(95356a0), missing-SAR compatibility (78e79d3), and budget diagnostics
with bounded JPEG quality retry (0dfcfb1). Preserve earlier accepted
transport, exact frame gates, decoder recovery, A/V compensation, original
media playback and export. No runtime patch is needed to record acceptance.

## User evidence: adaptive quality on 2.mp4

Previously reported source 21400e0b (2.mp4, 1920x1080 H.264, 60fps,
16038 frames, 267.3s) failed at 78e79d3 with the generic
encode-failed-or-unsupported-pts. User confirms updating 0dfcfb1 and
supplied the following measured events from the successful preparation:

| q | Stop reason | Pack bytes | Source frames observed | Output stamps observed | Last end us | Encode ms | Exit code/status |
|---:|---|---:|---:|---:|---:|---:|---|
| 5 | source-budget | 537133056 | 9052 | 9051 | 150850000 | 22484 | 62097 / 1 |
| 9 | source-budget | 537133056 | 13311 | 13310 | 221833334 | 32579 | 62097 / 1 |
| 15 | complete | 444307195 | 16038 | 16038 | 267300000 | 39857 | 0 / 0 |

Both failed attempts measured 262144 bytes over the published pack cap
536870912 bytes. Explicit quality-retry events q5->9 and q9->15 followed;
remainingMs 600000, 577471, 544842 at the three starts. A stopped partial
pack is not a published proxy; output stamps are not verified JPEG
packet counts for the failed attempts. q15 completed within budget:
sar-verified 16038, encode-verified q15/16038/444307195/encodeAgeMs95869,
ready reused=false frames16038 bytes444307195 buildMs96027.
Both end and source duration equal 267300000us. Successful pack is
423.72 MiB (82.76% of pack cap),
leaving 88.28 MiB of pack allowance
(excludes index overhead). User supplied a subsequent WFS-PROXY hit
timelineMs1000 targetMs0 ptsUs0 readMs38 requestAgeMs41. This is one
read sample, not measured display latency or a scrub-latency distribution.

The real trace confirms both adaptive transitions, size stop handling,
frame coverage and verified final index. It supports the prior size
hypothesis; the exact unlogged stop mechanism of the older generic
failure is still not independently established. q15 trades still-image
JPEG quality for pack size, not FPS or intended frame mapping.
Earlier two missing-SAR videos succeeded at 78e79d3; all three source
cases succeeded across the successive candidates.

## User evidence: project lifecycle

Initially user reported that after opening another project while Proxy
was preparing, choosing Save, then reopening the previous project, the
newly imported video's preparation did not continue. Source was reviewed;
no cause established and no code change made. User retested, including
closing/reopening the app, and reports Proxy preparation now continues.
Supplied WFS-PROXY excerpt:

| Source ID | Reused | Frames | Pack bytes | Build ms |
|---|---|---:|---:|---:|
| 7e2ab181 | true | 313 | 9537232 | 16 |
| 652c0de6 | true | 9873 | 303379018 | 29 |
| 89d9dd35 | true | 8507 | 184127785 | 26 |
| 39698b4d | false | 8768 | 253026174 | 28166 |

New source q5 complete: outputFrames8768, sourceFrames0 (the named
missing-SAR observation path is not used for explicit-square sources),
lastEndUs292558934 vs sourceDurationUs292558933, delta +1us, exit0/status0,
ageMs27603, encode-verified encodeAgeMs28103 and ready reused=false.
Three valid disk packs were reused; one fresh validated pack was built.
The excerpt does not include the original switch/cancel chronology;
accept user-confirmed retest and this recovery evidence, not an
independently reproduced causal fix. Cancelled partial jobs restart
from the beginning, not a saved encode cursor. Retain first intermittent
symptom as an observation to revisit only if it recurs; no claim every
project-switch sequence is proven reliable.

## Accepted checklist

| Item | Result | Evidence |
|---|---|---|
| Automatic preparation after Import | PASS | User report, prepare/ready |
| Ready/Unavailable status | PASS | User reports both |
| Missing-SAR compatibility | PASS | 3 source cases across follow-ups, verified long source |
| Budget/Adaptive Quality | PASS | Real q5->9->15 trace, exact verified index |
| Seek & Scrubbing | PASS | User report; single hit above, prior proxy evidence |
| Reuse on reopen | PASS | User report, 3 reused packs |
| Foreground playback cancellation/requeue | PASS | User report, no new full cancel trace |
| Project change/reopen | PASS on retest | User report plus reused/new-build excerpt; initial symptom not reproduced |

User accepted all eight. This is scoped Windows development acceptance,
not independent assistant execution, exhaustive stress certification or
a universal supported-codec/instant seek guarantee. Prior helper tests
remain as recorded (100152 budget-policy checks in each configuration).
Do not repeat tests merely to obtain an acceptance commit.

## Checkpoint and next stage

Latest accepted rollback 0dfcfb18f33de3f8c9486b19854c01c9a17a938f. Earlier 47f8466bce01e963e3ed8b9729582a4067692ddb
remains available. Verified pre-acceptance HEAD 48dcb78 has identical
non-docs tree to accepted runtime; delivery ZIP tree/blobs were previously
verified, binary not independently downloaded. This update is docs-only.
Do not rebuild, download a new overlay, or delete valid proxy caches.
Begin OPT-2.3d — Final Validation, see OPT2_3D_FINAL_VALIDATION.md.
Full OPT-2 visual and end-to-end exit checks remain open.
OPT-3 GPU Export Acceleration is not started.
