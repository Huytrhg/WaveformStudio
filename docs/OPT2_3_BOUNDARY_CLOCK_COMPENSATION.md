# OPT-2.3c - Boundary Clock Compensation

Date: 2026-12-01 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted rollback at original candidate checkpoint: 9d7c58606682754b54093022f56306b9f300ee89
Current accepted OPT-2.3c rollback: 47f8466bce01e963e3ed8b9729582a4067692ddb
Final acceptance record: OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md
Previous measured diagnostics runtime: d63ab641056c314f8094b6cb012b70dc8e676647
Base docs HEAD: 8bcfe72018601bc5e8c9dafce3c255bdd0e3153c
Candidate runtime: 375d84fe1c229729ba6eedec099118f97e417f89
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/b17bddc25e9365f89acafc70a782dd4399b2ab27.zip
Status: measured compensation 375d84f, retained unchanged in accepted 47f8466; latest three-run trace confirms five additional effective pulses with normal 1x restoration and continuous audio epochs. OPT-2.3c accepted; see OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md.

## Evidence and authorization

User supplied the log for d63ab64 and approved the proposed scoped
Boundary Clock Compensation. Recounted the actual 415-line file;
107 WFS-AV clock records (86 periodic sample, 5 play-request,
4 pause-request, 6 cut-before including timeline end, 2 cut-promoted,
3 cut-contiguous, 1 media-ready). Five Play runs, 102 snapshots with
an existing audio sink, all audioError=0 and audioDeviceFailed=false.
Run 1 spans 81134ms wall time, project 388..81305ms. Five internal cuts:
15025 and 31775ms verified decoder promotions; 21141, 27226, 49282ms
same-source contiguous fast paths. No WFS-HANDOFF rejected/fallback or
WFS-AV drift-reset in the supplied log. Audio epoch 1 survives all
five internal cuts; its stop corresponds to project end, epochs 2..5
stop after Pause. No new perceptual audio latency measurement.

At 15025ms, preload image-ready 397ms, promotion-ready 484ms,
switchMs=2, first-live-frame 53ms. At 31775ms target 20614ms,
image-ready 833ms, standby clock 20954ms (+340ms), stabilize-reseek
at 982ms, corrected image-ready 1666ms, promotion-ready 1799ms,
switchMs=1, first-live-frame 34ms. Confirms standby recovery works
in this actual trace. Previous 381ms fallback is historical only.

Periodic run 1 samples, in ms:

| Interval | n | Raw offset min/median/max | Conservative lead min/median/max |
|---|---:|---|---|
| Before first promotion | 14 | -35 / -11 / 22 | -65.333 / -50.333 / -10 |
| Between promotions | 16 | 23 / 55.5 / 91 | -13.834 / -7.867 / 31 |
| After second promotion | 48 | 88 / 137 / 184 | 67.333 / 75.4165 / 107.066 |

Raw offset is audio processed clock minus project Timeline. Conservative
lead subtracts any positive distance from mapped source position to the
committed frame's end. This accounts conservatively for coarse player
position reports; it is NOT a direct measurement of speaker/display
latency. At timeline 15947ms, raw +91ms but conservative -10ms, hence
do not accelerate on this observation alone. At timeline 34717ms,
raw +161ms, conservative +93.4ms. Last cut-before at timeline 81305ms
shows raw +173ms. Step-like offset increases after verified promotion
suggest residual startup lag; no evidence of unbounded continuous drift
within the sampled long segment. The old one-second log cannot prove
what a 200ms feedback loop would do, nor its achieved improvement.

## Scoped implementation

Runtime files: CMakeLists.txt, timelineplayback.cpp/.h, new
timelineclockcompensation.h. New pure C++ test and test CMake target.
timelineaudio.cpp/.h, timelineavclockdiagnostics.h, strict handoff gate,
preloader/stabilization, proxy and renderer/export remain byte-identical
to measured d63ab64. No independent project/audio master clock, artificial
offset to Timeline, seek, project timing/schema modification, PCM
resampling, or changes to existing >350ms/>1000ms audio drift policy.

- Arm only AFTER actual verified promotion (not contiguous cuts, cold
  seeks, fallback or gaps), if the same healthy active/error-free audio
  sink epoch existed before and survives after updateUi, mix not muted
  and volume >0, promoted player has no source audio output, normal 1x
  readback and enough incoming segment length. One episode per promotion.
- Existing 20ms transport/UI update services policy, no extra timer.
  Warm up >=500ms, sample no more frequently than 200ms, observe for
  up to 3000ms. Require active matching original-source decoder, running
  Media, no seek/Proxy-only image or export, valid committed frame
  interval <=100ms and mapped source distance within 100ms, healthy
  unchanged audio epoch, forward source and processed audio clocks.
  Reject missing/invalid offsets or |raw offset|>250ms.
- Require three consecutive samples with raw offset >=75000us and
  conservative lead >=35000us. Apply QMediaPlayer::setPlaybackRate(1.05)
  only to active silent video decoder. Audio remains 1x, timeline still
  maps the real player position. No explicit decoder seek, no fake
  image or movement of the playhead, no weakened exact-frame check.
- Maximum requested pulse duration 4000ms, session budget 7000ms.
  Require >=1500ms of segment remaining at start; restore at <=500ms
  remaining, or any cut. Two consecutive low samples (raw <=35000us
  or conservative lead <=0), negative offset, invalid data, failed
  forward progress, changed epoch/backend/rate, time budget stop it.
  These are event-loop checked limits, not a hard real-time guarantee
  if GUI thread is blocked. No further pulse within the same promotion.
- Track exact player with QPointer; clear ownership before setPlaybackRate(1.0)
  on stop. Restore request at Pause, Seek, leave, refreshPlan, beginAt,
  gap, cut/end, including before recycle, and in service failure paths.
  Export pauses existing Timeline first. Backend readback is checked;
  if temporary rate rejected or unexpectedly changes, disable further
  compensation for the TimelinePlayback lifetime. If 1x restoration
  readback fails, warn, pause, suspend current Timeline audio and guard
  future Timeline Play until restoration succeeds; user may need to
  reopen application. Normal compensation does not suspend audio.
  The Qt playbackRate property is not supported uniformly by all
  backends and a property readback does not prove effective rate or
  restoration at the actual device. Source Preview and export regression
  must be checked; no full Qt integration test was run here.
- Process-local opt-out environment variable
  WFS_DISABLE_BOUNDARY_CLOCK_COMPENSATION=1; checked in constructor,
  no persisted project setting, accepted diagnostics logic retained.
  Useful for A/B with same binary or disabling if backend rate changes
  cause stutter. Remove variable or set 0 and restart to enable.
- Log WFS-AV compensation-armed, compensation-start (offsetUs,leadUs,
  rate,epoch), compensation-stop (reason, age, rateRequested, rate,
  lastOffsetUs,lastLeadUs; last sample, not necessarily stop instant),
  compensation-disabled, compensation-restore-failed; normal clock
  records gain videoRate and compensating. No private path logging.
  Existing audio epoch and promotion diagnostics unchanged.

## Verification

Locally compiled Linux C++17 helper/tests with exact diagnostic header:
timelineavclockdiagnostics.h 962d10e763e49b1d81a6c357af3fc2ce81314b07
timelineclockcompensation.h cb6399674a859ded2b3fe1824a4719616173c894
tests/previewseek/test_clock_compensation.cpp ee9f95b9f1a3ee12df15225ca72da6d2a60b9ec8
g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic: PASS 150033 checks.
g++ -std=c++17 -O1 -g -Wall -Wextra -Werror -pedantic
-fsanitize=address,undefined -fno-omit-frame-pointer -no-pie:
PASS 150033 checks.
Tests use two actual logged samples and validate conservative lead,
missing/invalid clock/PTS, thresholds, warmup, sample cadence, one
pulse, low-sample hysteresis, negative offset, lost clock, no progress,
remaining segment and time budgets, explicit cancel, randomized
arithmetic and threshold matrix. Pure policy, not Qt player execution.
Source diff reviewed including current audio mix and export/leave
lifecycle. CMake-listed files all present. Four delivery blobs verified.
Qt SDK/Windows application build and runtime unavailable here; no
measured after-fix offset, playbackRate effectiveness or perceptual
improvement. GitHub-generated ZIP not downloaded/verified as binary
here. Do not merge delivery-only commit.

## Targeted Windows retest

Overlay all four files on d63ab64 (not bare 9d7c586), close app,
Run CMake, Clean/Rebuild Release. Preserve proxy packs.
1. Repeat same continuous 81s project with audible audio, after caches
   ready, from roughly the same start. Include two promoted cuts and
   same-source cuts. Inspect compensation events and subsequent samples
   versus baseline raw and conservative lead distributions; confirm
   unchanged audio epoch across promoted cuts, no new fallback or
   drift-reset, no audible or visible regression. Not every promotion
   should require a pulse; a small/coarse offset should not trigger.
2. If pulse appears, verify rate=1.05 only inside episode, restore
   rate=1 after stop, stable frame and clip mapping. Brief Pause/Seek/
   Resume and Source Preview playback after a correction; verify 1x.
   If noticeable new stutter or restore failure, disable compensation
   or return to d63ab64/accepted baseline. Do not require exhaustive
   repetition of already accepted prior checklists.
3. Send WFS-AV, WFS-HANDOFF and relevant WFS-PRELOAD/WFS-SEEK logs;
   compare same runs and interpret actual sink state/epochs, timing,
   frame timestamps and subjective observation. Optional same-binary
   A/B with opt-out environment flag and restart, if useful. Do not
   establish acceptance from rate request or one synthetic test alone.
   Aim to reduce persistent post-promotion software offset without
   regression; do not claim measured acoustic lip-sync or universal
   gapless playback. Latest accepted rollback remains 9d7c586.
   Automatic Proxy preparation/status and final OPT-2.3d/OPT-2 open.

## OPT-2.3 Standby Decoder Recovery candidate (2026-12-01)

Two Windows retest logs at 375d84f: changed arrangement with one promotion
showed correct no-compensation behavior (94 samples, videoRate=1; last raw
+90ms, conservative lead +22.533ms); no controlled before/after comparison.
Subsequent alternating-source test (259 lines, 103 WFS-AV snapshots, two
Play runs, first 79780ms) confirms one actual compensation pulse at
timeline 6750ms promotion. Start at timeline 7598ms / age 905ms,
raw +132ms and conservative +65ms; stop at 9466ms / age 2688ms,
last +54ms and -13.534ms, rate=1, same audio epoch 1. Subsequent
periodic raw offsets +27,+26,+5,+4ms. No drift-reset or restore-failed.
Evidence of effective software-clock catch-up in one instance, not
acoustic measurement or universal synchronization. Five of six
noncontiguous promotion attempts succeeded, one fallback; one contiguous
cut also succeeded. Keep compensation unchanged.
At timeline 13422ms, target 15600ms (30fps frame boundary), reused decoder
captured correct PTS 15600000us at age486ms. Correction 1 age719ms with
sink PTS15633333us, correction 2 age1452ms with sink PTS15566667us,
miss at2153ms. Fallback paint-start34ms, primary committed gate147ms,
cut-before to media-ready189ms; audio epoch1 stopped and epoch2 started.
Second run fresh decoder exact image532ms, stable614ms, switch1ms,
first-live-frame39ms, epoch3 retained. Reuse/timestamp mismatch observed;
underlying Qt backend cause not proven. User chose recovery before
Automatic Proxy Preparation & Status, then authorized implementation.
Candidate 84828b415e38ab430786a516d56d4f1f0bfefcc7; see OPT2_3_STANDBY_DECODER_RECOVERY.md. Preserve 3s lookahead,
strict stabilization/promotion and original transport. On reused
decoder correction timeout (before second identical correction), or
eligible terminal failure, allow one fresh standby attempt if estimated
remaining budget >=1100ms. Bound to min(2600,2850-firstAge,
floor(min(remainingTimelineMs,3000)*100/105)-150). Count teardown/open
in new attempt clock; actual cut uses poll(0), never reopen there.
If insufficient time keep old correction/fallback. Cancel generations,
retain independent fallback image; new decoder must independently
stabilize. No third active decoder, no proxy/audio/compensation changes.
Pure C++ policy PASS 200018 checks optimized and ASan/UBSan, exact
tested blobs verified. No Qt SDK/Windows runtime test here. Verified
five-file delivery 7a47016bab6253a028970ead52f0d9cd4e2640c8 overlays 375d84f, do not merge.
Retest saved alternating-source project; if correction failure recurs
inspect recovery-start/opened, promotion-ready recovery=true,
promoted or safe fallback, audio epochs and rate restoration. No
guarantee of eliminating every fallback. Latest accepted rollback
9d7c586. OPT-2.3c and final validation remain open; Automatic Proxy
Preparation & Status deliberately deferred.

## Final acceptance cross-reference (2026-12-01)

OPT-2.3c accepted at 47f8466 after the user's three complete runs and
explicit smooth video/audio confirmation. Earlier pending instructions
in this historical record are superseded. See OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md for
actual evidence, limitations and next scope. No runtime changes for acceptance.
