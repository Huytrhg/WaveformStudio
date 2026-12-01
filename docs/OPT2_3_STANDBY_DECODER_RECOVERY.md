# OPT-2.3 - Standby Decoder Recovery

Date: 2026-12-01 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted rollback at original candidate checkpoint: 9d7c58606682754b54093022f56306b9f300ee89
Current accepted OPT-2.3c rollback: 47f8466bce01e963e3ed8b9729582a4067692ddb
Final acceptance record: OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md
Measured compensation checkpoint: 375d84fe1c229729ba6eedec099118f97e417f89
Base docs HEAD: a1d438489087ca1840cfa8de098a2035fbcbbfd7
Candidate runtime: 84828b415e38ab430786a516d56d4f1f0bfefcc7
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/7a47016bab6253a028970ead52f0d9cd4e2640c8.zip
Status: historical 84828b4 evidence (14/15 promotions, one fresh recovery timeout); superseded by accepted 47f8466, including one successful fresh recovery. See OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md.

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

## OPT-2.3 Standby Frame Boundary Recovery candidate (2026-12-01)

User supplied three complete Play runs at 84828b4, same alternating-source
project ending at 87712ms. Recounted actual 613 lines, 290 WFS-AV clock
records (287 with audio sink), 14/15 noncontiguous promotions, 3/3
contiguous cuts. First-live-frame 36..58ms, switchMs 1..2ms. Wall durations
87964, 88139, 87862ms. Run1 audio epoch1, run2 epoch2->3 at fallback,
run3 epoch4. Five rate pulses; all restored 1x, no pulse-related sink
reset, drift-reset or reported audio-device error. Keep compensation.

Run2 timeline13422ms / source15600ms reused standby image-ready age457,
correction1 age625 with playerMs15600 and sinkPTS15633333us. Recovery
at1327ms (remaining1653ms, budget1424ms), replacement/open request19ms.
Fresh image-ready493ms; still next frame at correction1 age641, previous
frame PTS15566667us at correction2 age1368. Miss fresh-recovery-deadline
age1455. Fallback exact prepared image paint-start54ms, primary gate141ms,
cut-before to media-ready188ms, audio epoch2->3. Run1/run3 passed same cut
without fresh recovery. Thus replacement alone does not solve the adjacent
frame mismatch; backend handling of same-position seeks at frame boundaries
is a hypothesis, not a proven Qt-internal cause. User approved focused
two-step correction ("OK bạn") before automatic Proxy preparation.

Candidate 47f8466bce01e963e3ed8b9729582a4067692ddb; see OPT2_3_STANDBY_FRAME_BOUNDARY_RECOVERY.md.
Only TimelinePreloader and new pure helper/build/test files changed.
Known exact target candidate, paused seekable matching decoder clock at
target, known adjacent wrong sink interval (gap <=1000us, each width
<=100000us) enable one detour per decoder attempt if time permits.
Choose temporary position outside both intervals inside source, preferably
earlier, step max(80ms,2*ceil(max interval width/1000)+17ms).
Example target15600, next frame interval modeled at30fps ->15515ms.
Ignore outward callbacks for image capture. Poll requires paused matching
decoder, actual clock at temporary position and actual private-sink
interval covers temporary position but excludes original target. Then
seek original target, normal exact capture/quiet/promotion. One existing
correction slot, no extra decoder/Play or new job deadline. Outward <=350ms,
return <=700ms, entire detour <=1120ms, minimum available >=500ms.
Budget capped by existing attempt deadline and conservative remaining
cut time (1.05x allowance,150ms guard). No new detour or verified return
at actual cut. Failed detour uses bounded fresh recovery/ordinary
correction if eligible or safe fallback; original exact still preserved.
Old strict gate, standby/recovery constants, transport, audio, compensation,
Proxy, export and renderer unchanged. Pure C++17 helper checks PASS
200034 optimized and ASan/UBSan, exact blobs verified. No Qt SDK/Windows
execution here. Four-file delivery-only snapshot 50bbe478f175e7be3481eaeab221f4c18617403d
overlays 84828b4; do not merge. Targeted Windows retest pending. Keep
9d7c586 accepted rollback; OPT-2.3c not fully accepted. Automatic Proxy
Preparation & Status remains deferred. No claim of universal gapless
playback or actual acoustic/display latency.

## Final acceptance cross-reference (2026-12-01)

OPT-2.3c accepted at 47f8466 after the user's three complete runs and
explicit smooth video/audio confirmation. Earlier pending instructions
in this historical record are superseded. See OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md for
actual evidence, limitations and next scope. No runtime changes for acceptance.
