# OPT-2.3 - Standby Decoder Recovery

Date: 2026-12-01 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Latest accepted rollback: 9d7c58606682754b54093022f56306b9f300ee89
Measured compensation checkpoint: 375d84fe1c229729ba6eedec099118f97e417f89
Base docs HEAD: a1d438489087ca1840cfa8de098a2035fbcbbfd7
Candidate runtime: 84828b415e38ab430786a516d56d4f1f0bfefcc7
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/7a47016bab6253a028970ead52f0d9cd4e2640c8.zip
Status: candidate; targeted Windows retest pending.

## Evidence and authorized scope

The user changed clip arrangement between diagnostics and compensation
retests; do not treat those runs as controlled before/after measurement.
The first 375d84f retest showed no rate pulse: compensation armed and
stopped at budget (3009ms) with last raw offset +90ms, conservative lead
+22.533ms below 35ms threshold. All 94 sampled rates 1x; no unwarranted
intervention. Subsequent test alternated two sources more often. Re-read
the user's actual 259-line pasted trace. 103 WFS-AV clock records across
two Play runs (89/14, 85 periodic samples), first run wall time 79780ms.
Five of six noncontiguous promotion attempts successful; one same-source
contiguous cut. No drift-reset or compensation restoration failure.
The user asked whether to fix remaining fallback before Automatic Proxy
Preparation & Status, then explicitly agreed ("ok bạn") to scoped
Standby Decoder Recovery on 375d84f. Automatic preparation was not
committed and is deferred.

### Compensation evidence retained

Promotion at timeline 6750ms; compensation-start at timeline 7598ms,
age905ms, raw offset +132000us, conservative lead +65000us, rate1.05.
compensation-stop at timeline9466ms, age2688ms, last offset +54000us,
last lead -13534us, restored rate1. Audio epoch1 unchanged throughout
this 1783ms episode; subsequent periodic offsets +27,+26,+5,+4ms.
No reset caused by the pulse. This is evidence of software-clock
catch-up and Qt property restoration in a real trace, not measurement
of acoustic/display latency, not universal synchronization, and not
new full OPT-2.3c acceptance. Keep compensation and its thresholds
unchanged. Remaining fallback does not establish that rate change
caused the standby decoder failure.

### Actual fallback

At timelineMs=13422, targetMs=15600 (source 30fps):
- start reused=true; image-ready PTS15600000us after486ms.
- stabilize-reseek attempt1 age719ms, playerMs15600,
  private sink PTS15633333us (next frame).
- stabilize-reseek attempt2 age1452ms, playerMs15600,
  private sink PTS15566667us (previous frame).
- boundary-correction-timeout age2153ms, corrections2.
- WFS-HANDOFF rejected reason=not-prepared, then fallback.
  Audio epoch1 stopped, exact prepared still used, paint-start34ms.
  Primary image gate ready waitMs147 (accepted existing primary
  rounding/near-frame policy; do not equate it with the stricter
  standby half-open exact-promotion predicate).
  media-ready at wallDelta189ms from cut-before, audio epoch2 started.
  This is an observed transport interval, not measured acoustic gap.
- On second run, same timeline/target fresh decoder image-ready532ms,
  promotion-ready614ms, switchMs1, first-live-frame39ms; same audio
  epoch3 across that cut. Fresh path can work here but this does not
  prove that opening fresh always succeeds or prove a Qt-internal cause.

The existing strict rejection is correct. Trying a second identical
paused seek until 2153ms uses most of the 3000ms lookahead. Favor one
fresh attempt earlier, only when budget allows. No arbitrary timestamp
tolerance expansion, no clock rewrite, no disabling safe fallback.

## Implementation

Five runtime/build files: CMakeLists.txt, timelineplayback.cpp,
timelinepreloader.cpp/.h, new timelinerecoverypolicy.h.
New test and test CMake target. Existing timelinestandbypolicy.h,
timelinehandoffpolicy.h, timelinepreloadpolicy.h, clock compensation
policy and actual service/arm/stop methods, proxy store/index/format,
audio mix and original seek/export/render/project schema unchanged.

- Keep original 3000ms lookahead, 1200ms initial acquisition and
  2600ms stabilization limits, two paused corrections when the
  original path is appropriate. FirstAttemptReused and
  recoveryAttempted track a single logical preload job; reset on
  new request, cancel or successful promotion.
- TimelinePlayback::servicePreload passes a positive remaining
  project distance only for running Media, live matching upcoming
  boundary request, no pending seek/refresh/gesture/export,
  matching outgoing original-media player/source, PlayingState,
  non-stalled/non-invalid/non-ended status and rate readback 1x or
  existing 1.05x. Read the outgoing player position and use max of
  existing project position and clamped live mapping. No extra
  playback clock, position change, or independent timer.
- WfsRecovery::freshBudget accepts only a Boundary job whose initial
  decoder was reused and whose recovery has not been attempted.
  Budget is min(2600ms, 2850ms-firstAttemptAgeMs,
  floor(min(remainingTimelineMs,3000)*100/105)-150ms).
  Require >=1100ms. 150ms guard and conservative 1.05x estimate
  reserve cut margin; not a real-time promise. Compile-time checks
  tie 3000 and 2600 constants to existing policies.
  With assumed full 3000ms initial distance, at trace age1452ms,
  remaining1548ms gives budget1324ms; observed fresh614ms would fit.
  At age2153ms and remaining847ms no fresh attempt authorized.
  Actual remaining distance in application may differ.
- When existing paused correction times out and would otherwise issue
  another, try fresh recovery before the next identical correction.
  If budget/eligibility fails retain original correction. Eligible
  terminal acquisition/stabilization/backend failures may also attempt
  recovery if budget remains. No retry for no-target-video. A fresh
  initial decoder or Scrub job cannot get a fresh recovery.
- Keep the same request and any exact independently owned fallback
  image (result or transport-pinned image). Revoke old sink generation
  and queued Pause, clear old promotion evidence; stop, detach and
  delete old standby before constructing new QMediaPlayer/QVideoSink.
  No simultaneous third player created by this path. Start attempt
  clock before teardown/open. Use original seek, bounded prime and
  stabilization policies, additional budget check on every busy poll.
  Fresh decoder must independently capture and verify exact PTS,
  position, paused state and quiet interval. At cut still require
  unchanged strict gate and correct segment end; no late reopen.
  takePromotable only polls with default remaining=0 at cut.
  A successful stable decoder may remain paused until cut; late
  invalidation rechecks old deadline and cannot reopen repeatedly.
- Log WFS-PRELOAD recovery-start (reason, firstAgeMs, remainingMs,
  budgetMs, corrections), recovery-opened (ageMs,budgetMs),
  recovery-skipped, miss with recovery flag and
  promotion-ready recovery=true/false. Existing Handoff and AV logs
  retained. No new media path/name logging. Recovery time is bounded
  by event-loop polling; a blocked GUI or backend stop/delete/open
  can exceed the estimate, so Windows latency and resource behavior
  must be tested. Does not guarantee eliminating all fallback.

## Verification

Locally executed pure C++17 tests:
timelinerecoverypolicy.h 20fbcaf28cfecb1ac47883ef08a02f74aad7aae5
tests/previewseek/test_recovery_policy.cpp b5c7f03b24ded8a039050df7bf07a1c0c46fbfb0
g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic:
PASS 200018 checks.
g++ -std=c++17 -O1 -g -Wall -Wextra -Werror -pedantic
-fsanitize=address,undefined -fno-omit-frame-pointer -no-pie:
PASS 200018 checks.
Includes actual first/second correction times, fresh readiness fitting
estimated budget, no retry at cut/for fresh/Scrub/after one recovery,
minimum/maximum and total budget, arithmetic extremes, randomized
reference/bound checks. Verified exact tested Git blob identities.
Reviewed source diff, including preservation of existing exact gate,
decoder generation invalidation and original audio/compensation paths.
All CMake-listed sources exist. Qt SDK absent; no full Qt application
build, Windows decoder integration, actual fresh recovery or latency
measurement executed by assistant. Five runtime/build delivery blobs
match runtime; GitHub-generated ZIP not downloaded as binary here.
Delivery-only tree must not be merged into development.

## Targeted Windows retest

Overlay all five files on 375d84f. Close app, Run CMake, Clean/Rebuild
Release. Keep existing Proxy. Save and reuse the alternating-source
arrangement containing 13422ms cut if possible.
1. Play through the full arrangement from before 6750ms, not merely
   start near 13422ms (that may use a cold rather than recycled standby).
   Repeat two or three times. Observe correct scene, no visible/audio
   interruption regression. No need to reconstruct earlier arrangement.
2. If original paused correction times out, look for recovery-start,
   recovery-opened, image-ready, promotion-ready recovery=true,
   WFS-HANDOFF promoted and first-live-frame, unchanged audio epoch.
   If no recovery is needed that is acceptable normal behavior but
   not direct runtime evidence of the recovery branch. If budget too
   short, expect bounded fallback, not infinite retry or wrong frame.
3. Quick Seek/Scrub/Pause/Resume regression. Keep Compensation
   rate/epoch checks; do not force rate pulse just to see a log.
   Send relevant WFS-PRELOAD, WFS-HANDOFF, WFS-AV and WFS-SEEK lines.
   Record actual success/fallback counts and user perception before
   closing OPT-2.3c. Latest accepted rollback stays 9d7c586.
Automatic Proxy Preparation & Status and final OPT-2.3d/OPT-2 remain.
