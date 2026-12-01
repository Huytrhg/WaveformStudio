# OPT-2.3 - Standby decoder stabilization

Date: 2026-12-01 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Base: 7e86babb6e12fe9b51b0618dcd228e76cdb28afa
Prior runtime: 5480e948c5588413f92e9af2610a7d0208ba2779
Candidate runtime: 9d7c58606682754b54093022f56306b9f300ee89
Latest fully accepted rollback before this candidate: fc7ebe863180fb0f2db87015a3598084a8870456
New accepted rollback: 9d7c58606682754b54093022f56306b9f300ee89
Prior tested proxy checkpoint: 2acfefe63a79ccf211d71069c15bc81c186d131c
Delivery-only ZIP: https://github.com/Huytrhg/WaveformStudio/archive/d78efb4e409bfc39a5c1a20d5bc1809862d21a67.zip
Status: ACCEPTED on 2026-12-01; all three targeted Windows retests
confirmed by the user. See OPT2_DUAL_DECODER_PROMOTION_ACCEPTANCE_2026-12-01.md.

## User feedback and actual failure

User reports six checklist items almost complete, except large overlap:
small overlap smooth and correct; large overlap stutters, eventually correct
scene. User supplied a detailed trace and authorized "OK bạn, hãy triển khai".
This was the pre-fix state. The later 9d7c586 retest is accepted;
see the acceptance record linked above.

At timelineMs=15025, targetMs=11578, AV1 1920x1080 29.97fps source:
- WFS-PRELOAD start boundary, reused=false.
- WFS-PRELOAD ready ptsUs=11544867 ageMs=526.
- WFS-HANDOFF rejected reason=decoder-not-exact: playerMs=11711,
  state=2 (paused), status=5, sink ptsUs=11778433, preparedPtsUs=11544867,
  matching=true. Player overshot target by 133ms; sink PTS moved 233566us
  from prepared image, roughly seven 29.97fps frames. The actual primary
  seek later confirms exact interval [11544867,11578234)us covers 11578ms.
  Preload image exists, but paused decoder no longer matches it.
- Fallback retained exact prepared image; cache-paint-start after 58ms.
  Primary reopened source; seek issued after 65ms. Real decoder image
  committed at waitMs=381, seekAgeMs=316. User's residual stutter is
  consistent with fallback. These measurements are not full screen or audio
  latency; final blank/Loading lines alone do not identify another failure.
- Existing promotion gate correctly rejected stale clock/sink evidence.
  No evidence that increasing initial lookahead or acquisition timeout alone
  would solve this observed mismatch.

Do not include original local path or filename in project records.

## Scoped implementation

Only CMakeLists.txt, timelinepreloader.cpp/.h and new timelinestandbypolicy.h
changed at runtime; new standalone test and test CMake target.
Original main transport, source mapping, strict WfsHandoff::promotable
predicate, Proxy, renderer, audio engine, exporter and ProjectController
remain byte-identical. No new decoder or file-format change.

Boundary state machine: Acquire -> PausePending -> Settling -> Stable,
with bounded Correcting and fail-closed paths.
- Initial acquisition still bounded by 1200ms, existing 3000ms lookahead.
  Boundary-only moving prime after 400ms rather than 250ms; a slower
  paused seek has more opportunity to finish. Existing scrub 250ms
  prime/450ms timeout unchanged.
- After capturing exact image, make it available immediately to existing
  presentation-only fallback via take(). Do not set boundaryReady_.
  Keep busy until decoder verified. Queue pause using a context-bound
  invocation outside videoFrameChanged, instead of waiting for take().
  Ticket/generation plus phase guard prevents obsolete callbacks from
  pausing a recycled, promoted, cancelled or new-job player.
  Poll may perform pending pause earlier if needed.
- After pause, sample exact player position, paused state, usable media,
  original source and request identity, known exact prepared/private-sink
  start/end interval using unchanged strict promotion predicate. Require
  matching observations across 60ms quiet window; reset quiet clock if a
  poll sees mismatch. This is sampled validation, not a guarantee about
  every instant between samples. Never accept mere Proxy or RAM image.
- If paused but still mismatched after 120ms settle grace, issue corrective
  seek to original target, only if seekable and paused. Discard previous
  promotion candidate (keep independently owned fallback image) and arm
  Correcting before setPosition. Accept only known exact frame as before;
  no Play/prime during correction. Each attempt allows up to 700ms for
  frame; maximum two corrective seeks per job; unpaused state fails after
  350ms. All stabilization bounded by 2600ms from original job start.
  A backend ignoring same-position seek may still fail safely. Do not
  widen clock tolerance or accept a nearest frame.
- On Stable, log promotion-ready and keep decoder evidence independent
  of image consumption. Poll revalidates stable evidence; if it drifts,
  revoke readiness, re-enter settling within original job budget.
  Actual promotion again applies unchanged exact gate and incoming segment
  end check. Original fallback if not ready when cut arrives.
- Fail clears readiness and pending generations, pauses standby, releases
  it if invalid or still playing on boundary failure; existing idle cap
  and lifecycle retained. Corrections are event-loop operations on the
  existing standby decoder; no unbounded loop or blocking wait.

Logs: WFS-PRELOAD image-ready (exact fallback image), stabilize-reseek
(attempt, playerMs, ptsUs), promotion-ready (playerMs, ptsUs, quietMs,
ageMs, corrections), promotion-invalidated, miss with reason; original
WFS-HANDOFF promoted/rejected/fallback/first-live-frame retained.
Rejection includes stage and correction count when not prepared.

## Verification

Standalone tests executed in Linux, g++ C++17:
- -O2 -Wall -Wextra -Werror -pedantic: PASS 250050 checks.
- -O1 -g -Wall -Wextra -Werror -pedantic
  -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie:
  PASS 250050 checks.
Exact tested blobs:
timelinestandbypolicy.h 15873da1d306acb4d3bca4b35b4a9ca45df4e921
tests/previewseek/test_standby_policy.cpp e730e262c32dcf301a49fada9b6eb085668287e6
timelinehandoffpolicy.h ac92deb333f1030a9cf140f689b2954d7d39c648 (unchanged).
Tests use actual overshoot and PTS interval, clock/sink mismatch, quiet
window, two corrective attempts, total deadline, queued-pause guard,
scrub separation and randomized safety invariants. Pure logic only;
not a QMediaPlayer/Qt integration or real media decode test.
Qt SDK absent in assistant environment; Windows application build, actual
pause/seek timing and cut improvement require user validation.
Checked all CMake-listed files exist. Four-file delivery tree verified
against runtime. GitHub-generated ZIP not downloaded/verified as binary
in assistant environment. Delivery-only tree must never be merged.

## Retest

Overlay exactly four runtime files on 5480e94, all beside CMakeLists.txt.
Close app, Run CMake, Clean/Rebuild Release. Preserve existing Proxy.
1. Repeat the large-overlap arrangement, start playback at least 4-5s
   before cut (same timeline/source times if convenient). Expect
   image-ready -> promotion-ready -> promoted -> first-live-frame.
   If clock overshoot occurs, expect stabilize-reseek before
   promotion-ready. No mandatory correction if exact paused seek succeeds.
   Report whether visible stutter and audio interruption remain; include
   relevant WFS-PRELOAD/WFS-HANDOFF/WFS-SEEK lines on failure.
2. Briefly repeat small overlap and adjoining clips; ensure correct
   scene and smooth transition, no regression. Try large overlap twice.
3. Quick random Seek/Scrub after Proxy ready, Pause/Resume smoke check.
   No need to rerun all six prior checks or unrelated export/Glow benchmarks.
The residual overlap case and all three targeted checks were confirmed
on 2026-12-01; OPT-2.3b accepted. Retain prior tested checkpoints.
Independent continuous project/audio clock assessment, import-time proxy
preparation/status and final OPT-2.3 validation remain open.

## OPT-2.3b Dual Decoder Promotion and Standby Stabilization ACCEPTANCE (2026-12-01)

User explicitly confirms all three targeted Standby Decoder Stabilization
checks passed and asks to accept Dual Decoder Promotion and update GitHub.
Accepted runtime: 9d7c58606682754b54093022f56306b9f300ee89.
See OPT2_DUAL_DECODER_PROMOTION_ACCEPTANCE_2026-12-01.md. This supersedes the pending-retest status
of 9d7c586 and the partial promotion result at 5480e94. Latest accepted
rollback for subsequent work: 9d7c586; retain fc7ebe8 as the earlier fully
accepted transport baseline, 2acfefe as the tested indexed Proxy checkpoint,
and 5480e94 as the partial promotion checkpoint.
The accepted scope is large/small overlaps and adjoining cuts, correct
scene, smooth transition and no clearly audible interruption in the tested
cases, plus retained Seek/Scrub and Pause/Resume behavior, combined with
the earlier near-complete promotion checklist. No new trace, measured cut
latency, A/V drift, promotion/fallback counts, full Qt test run or new
export benchmark was supplied at acceptance. Do not infer that every cut
used promotion, that all media are gapless, or that an independent master
clock has already been implemented.
OPT-2.3a indexed seek has user-confirmed smooth behavior after Proxy ready;
OPT-2.3b accepted. Existing bounded audio continuity on verified promotion
is retained. OPT-2.3c independent project/audio clock remains an open
assessment, not an authorized rewrite; measure residual continuity/drift
before changing the accepted clock. Automatic Proxy preparation at import
and visible preparation/status remain open, followed by targeted final
OPT-2.3d and OPT-2 consistency validation. Do not repeat the accepted
three-item or earlier six-item checklist solely to record this acceptance.
Docs-only update; no rebuild, regeneration, new runtime delivery or
code change required. OPT-2 and release-wide acceptance remain open.
