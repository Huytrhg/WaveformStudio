# OPT-2.3 - Standby Frame Boundary Recovery

Date: 2026-12-01 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted rollback at original candidate checkpoint: 9d7c58606682754b54093022f56306b9f300ee89
Current accepted OPT-2.3c rollback: 47f8466bce01e963e3ed8b9729582a4067692ddb
Final acceptance record: OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md
Previous measured recovery checkpoint: 84828b415e38ab430786a516d56d4f1f0bfefcc7
Base docs HEAD: c04847a8fc69377b41ae2bf40c1d5c77f3637d01
Candidate runtime: 47f8466bce01e963e3ed8b9729582a4067692ddb
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/50bbe478f175e7be3481eaeab221f4c18617403d.zip
Status: ACCEPTED as part of integrated OPT-2.3c at 47f8466. Three runs pass all 18 cuts; direct detour return timed out once, successful fresh recovery retained audio. See OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md.

## Evidence and scope

The user supplied all three complete Play runs at 84828b4 from the
alternating-source project. Actual 613 log lines, 290 WFS-AV snapshots,
287 with audio sink; each project duration 87712ms. Wall elapsed
87964, 88139, 87862ms. 14 successful promotions of 15 noncontiguous
cuts; three contiguous cuts at 36038ms all successful. Successful
promotion switchMs 1..2ms, first-live-frame 36..58ms. One fallback
at 13422ms in run2. Run1 and run3 retain audio epoch1 and4 respectively;
run2 epoch2->3 at fallback. Five compensation-start events, each
rateRequested=true stop returns rate1; no drift-reset or restoration
failure. All audio sink snapshots report audioError=0. No new
perceptual playback or acoustic synchronization measurements.

| Cut (ms) | Run1 | Run2 | Run3 |
|---|---|---|---|
| 6750 | Promotion | Promotion | Promotion |
| 13422 | Promotion | Fallback | Promotion |
| 26289 | Promotion | Promotion | Promotion |
| 36038 | Contiguous | Contiguous | Contiguous |
| 51172 | Promotion | Promotion | Promotion |
| 56639 | Promotion | Promotion | Promotion |

At failing timeline13422ms / source15600ms:
- Reused decoder found exact PTS15600000us at age457ms. At age625ms
  playerMs15600 but sinkPTS15633333us (next frame). First correction
  timeout invoked the existing one fresh recovery at age1327ms;
  remaining1653ms, budget1424ms. Replacing standby and issuing source
  open request took19ms (not full media load).
- Fresh decoder image-ready at age493ms; first correction at641ms
  still playerMs15600 and sinkPTS15633333us; second at1368ms
  playerMs15600 and sinkPTS15566667us (previous frame).
  Fresh recovery deadline reached at1455ms, 31ms after nominal
  budget due to polling/event-loop timing. No repeated fresh restart.
- Strict handoff rejected not-prepared. Exact prepared image used,
  paint-start54ms, primary committed-image gate141ms, media-ready
  wallDelta188ms from cut-before. Audio epoch2 stopped, epoch3 began.
  Primary metadata interval ends at15600000us, consistent with the
  existing primary gate's tolerance; it does NOT satisfy the stricter
  standby half-open gate. Do not widen that gate or treat these
  software log times as measured screen/speaker latency.
- Run1 and run3 succeeded at the same 13422ms cut without fresh
  recovery (promotion-ready age540/562ms). The failure is intermittent.
  Reuse alone cannot explain it because a fresh standby reproduced it.
  Same-position seek/Pause ordering near a frame boundary is a
  plausible explanation, not a proven internal backend defect.

User approved implementing Standby Frame Boundary Recovery after the
analysis. Preserve verified compensation; do not start unrelated
Automatic Proxy Preparation & Status or independent-clock redesign.

## Scoped implementation

Runtime/build files changed: CMakeLists.txt, timelinepreloader.cpp,
timelinepreloader.h, new timelineframeboundarypolicy.h.
Test source and test CMake target are development-only.
All other runtime blobs, including timelineplayback.cpp, existing
strict WfsHandoff gate, standby/recovery policies, compensation,
audio mix, indexed Proxy, MainWindow/render/export, project schema
are unchanged.

### Entry and target choice

Only during an existing paused boundary corrective seek, require
a matching valid exact decoded candidate, valid current private-sink
frame, same source/request, seekable paused player reporting target,
and sink interval NOT covering target. Both intervals must have
known positive widths <=100000us and be adjacent with nonoverlapping
gap <=1000us. This gap tolerance is only a detection condition, not a
promotion tolerance. If clock is wrong too, timestamps are missing,
frames are not adjacent, or budget is insufficient, original
corrective path remains. No Scrub detour.

Select an in-source integer-ms temporary position outside both
intervals. Prefer floor(earlier frame start /1000) minus
max(80ms,2*ceil(max frame width /1000)+17ms); if too near source
start try ceil(later frame end/1000) plus the same step. Require
position < duration. In the modeled 30fps next-frame case from the
log, target15600ms, target interval [15600000,15633333)us, next
[15633333,15666666)us, yields15515ms. Wrong sink end is modeled
from the source frame cadence, not directly logged at correction.
No change to sourceIn, timeline boundary, or actual target.

### State and bounds

- Use one existing correction slot, one detour per decoder attempt.
  Clear promotion candidate and queued-Pause generation before
  outward setPosition. Keep independently owned exact result /
  transport-pinned fallback. Outward videoFrameChanged does not
  cache any image, prepare promotion, or queue Pause.
- Poll verifies actual current player source, paused/seekable usable
  media, matching source key, clock at temporary position and
  valid sink interval covering it but excluding original target.
  A changed clock or frame alone is insufficient. Only then issue
  return setPosition(original target), rearm ordinary exact capture
  before call. No Play in either step. Existing settling and
  60ms quiet verification and final exact promotion gate remain.
- Outward verification limited to350ms; return uses original700ms
  correction deadline (compile-time matched). Entire detour including
  capture and settle limited to1120ms, with actual cap
  min(attemptDeadline - jobAge,
      floor(min(remainingTimelineMs,3000)*100/105)-150,
      1120ms).
  Require at least500ms. Attempt deadline is original2600ms or
  existing smaller fresh-recovery budget. Never restart job clock
  to extend it. Original1200ms acquisition and 3000ms lookahead
  unchanged. This uses the existing outgoing-clock estimate;
  limits are sampled/event-loop checked, not hard real time.
- Existing poll(remaining) supplies live matching boundary distance.
  Actual-cut poll(0) cannot start detour or verify outward return.
  When outward/whole detour expires, clear temporary state, try
  original bounded fresh recovery if eligible and guard permits;
  otherwise use remaining ordinary correction slot or fail safely.
  No new detour-specific retry at cut. The ordinary corrective
  behavior outside this added path remains as before. Fresh
  decoder can receive its own one detour within its existing
  budget, not another fresh restart. Cancel, release, reuse and
  successful promotion reset state with existing callback generation
  protections. Never promote a temporary frame or a stale still.

### Logs

WFS-PRELOAD frame-detour-start: original target, awayMs, wrong
sinkPtsUs, ageMs, budgetMs, correction index, recovery flag.
frame-detour-return: verified awayMs/playerMs/ptsUs/endUs,
detourAgeMs. frame-detour-skipped: eligible adjacent mismatch
without enough estimated budget. frame-detour-abort: reason and
ages. promotion-ready frameDetour=true means the current
successful correction used the verified outward-return sequence;
false can mean no detour was necessary or a later ordinary
correction succeeded. Old image-ready, stabilization, fresh
recovery, handoff and AV events are retained.

## Verification

Executed pure C++17 helper test in Linux g++:
timelineframeboundarypolicy.h 495a26ec5513f47aee2c542e9e7edf383284e345
tests/previewseek/test_frame_boundary_policy.cpp 0f16cee25f68d71e7e4496f4c0d96f0c4529aa9b
-O2 -Wall -Wextra -Werror -pedantic: PASS 200034 checks.
-O1 -g -Wall -Wextra -Werror -pedantic
-fsanitize=address,undefined -fno-omit-frame-pointer -no-pie:
PASS 200034 checks.
Modeled logged adjacent PTS, original exact endpoint semantics,
clock/source/seekability gates, nonadjacent and invalid frames,
bounds near source start/end, overflow, existing fresh budget,
outward clock+sink verification, deadlines and randomized safety
invariants. Verified exact tested Git blob identities and reviewed
integration source diff. These tests do not execute Qt, actual decoder
lifecycle or two seeks on user's media. Qt SDK/Windows build and
playback unavailable in assistant environment. No measured success
rate or improvement of this candidate yet. All CMake-listed files
exist; verified four-file delivery tree/blob identities against
runtime. GitHub archive not downloaded as binary here. Never merge
the delivery-only branch.

## Targeted Windows retest

Overlay four files onto 84828b4, close application, Run CMake,
Clean/Rebuild Release. Preserve existing indexed Proxy.
Use the saved alternating-source project from the latest three
runs. Play from start through all cuts two or three times.
If adjacent mismatch recurs at 13422ms, look for
stabilize-reseek -> frame-detour-start -> frame-detour-return ->
image-ready for original target -> promotion-ready frameDetour=true
-> promoted -> first-live-frame, with continuous audio epoch.
If no detour is triggered, normal success is valid but not evidence
of the new branch. If detour aborts or fallback occurs, retain entire
related preload/handoff/AV trace and report perceptual interruption.
Do not change cut placement just to force a success. Quick seek/pause/
resume regression if convenient. Keep 9d7c586 accepted rollback
until user validation. Automatic Proxy Preparation & Status and
final OPT-2.3/OPT-2 validation remain open.

## Final acceptance cross-reference (2026-12-01)

OPT-2.3c accepted at 47f8466 after the user's three complete runs and
explicit smooth video/audio confirmation. Earlier pending instructions
in this historical record are superseded. See OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md for
actual evidence, limitations and next scope. No runtime changes for acceptance.
