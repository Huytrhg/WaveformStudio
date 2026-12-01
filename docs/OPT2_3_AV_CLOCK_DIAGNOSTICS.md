# OPT-2.3c - Continuous Timeline & A/V Clock diagnostics

Date: 2026-12-01 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted rollback at original candidate checkpoint: 9d7c58606682754b54093022f56306b9f300ee89
Current accepted OPT-2.3c rollback: 47f8466bce01e963e3ed8b9729582a4067692ddb
Final acceptance record: OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md
Base docs HEAD: f93e0f5714f1d9fac81ed76d30a4fd255a2f9eea
Candidate runtime: d63ab641056c314f8094b6cb012b70dc8e676647
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/acf697b1d4590a925e495a759a15e5679a0a6b64.zip
Status: historical measured diagnostic checkpoint d63ab64; superseded by accepted 47f8466 with bounded compensation and recovery. See OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md.

## Scope and reason for measurement first

The user accepted OPT-2.3b after all three targeted standby stabilization
checks passed, then authorized the next roadmap item. No new measured A/V
drift or residual stutter was reported after that acceptance. Preserve the
accepted behavior. This candidate adds instrumentation for the assessment
of OPT-2.3c, NOT an independent/master project clock, audio resampling,
new playback scheduling, new synchronization policy, or another
decoder-promotion change.

## Source audit at accepted 9d7c586

- TimelinePlayback::tick() has a 20ms timer. In Media, running project time
  maps from active QMediaPlayer source position via segment start/sourceIn,
  clamped to the current segment. In Gap, it uses gapClock_ elapsed time.
  In Waiting, position is held until the actual committed-image gate
  succeeds, except the existing bounded running catch-up path.
- updateUi() uses project time for video animation, effects, Timeline
  Audio, Spectrum and playhead. During verified promotion, the active
  player and its private sink are exchanged, and the incoming exact frame
  is committed. The transport stays in Media without a deliberate audio
  suspend. Existing 250ms startup audio grace tolerates a short transition
  to normal playback. No unconditional continuity for unprepared cuts.
- TimelineAudio::sync() anchors an independent QAudioSink to project
  position, writes mixed 48kHz stereo Int16 PCM in 960-frame chunks.
  Existing target is position*48 frames/ms; estimated processed audio is
  anchor_ + processedUSecs()*48000/1000000 frames. Only a difference
  >350ms sustained >1000ms invokes existing suspend/startSink recovery.
  Ordinary Pause/Seek/leave/changed audio regions or errors may reset it.
  Coarse player position notifications and asynchronous frame commits
  can produce transient apparent offsets. This is not an acoustic or
  end-to-end display latency measurement.
- Successful promotion continuity and Seek were user-confirmed. The
  prior failed 381ms fallback was repaired by standby stabilization and
  user retest; do not use that old failure as evidence of current drift.
  No reason to introduce independent clock extrapolation at this stage.

## Implementation: observation only

Six changed/new runtime/build files:
CMakeLists.txt, timelineaudio.cpp, timelineaudio.h, timelineplayback.cpp,
timelineplayback.h, timelineavclockdiagnostics.h. Two standalone test files
(test source and tests/previewseek/CMakeLists.txt) on development branch.

TimelineAudio:
- Keep public suspend() behavior and existing state resets unchanged;
  private suspendWithReason performs the same work and logs actual started
  sink stop. Reasons transport (generic explicit caller), reset,
  regions-changed, not-playing, no-regions, device-error, sustained-drift,
  write-error. Failed sink creation may have no audio-start; existing
  notices/deviceFailed_ still report failure.
- Monotonic process-local sinkEpoch_ increments on successful start.
  WFS-AV audio-start includes epoch/anchorMs; audio-stop includes epoch
  and reason. WFS-AV drift-reset records the existing pre-reset difference
  in sample frames and elapsed sustainedMs, no threshold changes.
- clockSnapshot() reads current sink epoch, anchorMs, processedUs,
  state/error, hasRegions, hasSink and deviceFailed. Missing sink means
  epoch=0, unavailable anchor/processed time=-1; do not treat as zero drift.

TimelinePlayback:
- Read-only traceAvClock with run ID and monotonic elapsed clock reset on
  each Play request. Normal sample at most once per second during
  updateUi() after existing audio sync; forced events additionally sample
  play-request, pause-request, seek-request, leave, cut-before, cut-promoted,
  cut-contiguous, media-ready and gap-enter. No extra playback timer.
  During Waiting without UI updates there may be no periodic sample;
  the next event and original WFS-SEEK trace identify the delay.
- Log run elapsedMs, previousTimelineMs, wallDeltaMs, current timelineMs,
  phase, segment bounds/sourceIn, raw playerMs/mediaStatus/playbackState.
  These are software snapshots, not a continuous high-resolution event
  trace. A cut-before sample intentionally uses outgoing segment mapping
  even when the current position is its exclusive end. Do not compare
  raw source positions across files as project discontinuities.
- In Media with correct active source identity and no presentation-only
  seek image, use committed frame metadata and mapped source time.
  sourceOutsideFrameUs is signed distance from mapped source time to
  actual committed frame interval: negative when source position is
  before frame start, positive past frame end, zero inside/on edges.
  Zero at exclusive end is not exact-frame coverage; no effect on gate.
  Unknown/invalid frame data is na, never treated as zero lag.
- audioMinusTimelineUs = anchorMs*1000 + processedUs - timelineMs*1000.
  Positive means estimated processed audio clock ahead; negative behind.
  It is not a direct measurement of the sound emitted by the device,
  video presentation, or perceptual lip-sync. An existing sink may be
  inactive/underrun, so interpret with state/error/epoch and region flags.
  audioRegions indicates a nonempty audio plan, not guaranteed decoded
  audible samples at that instant. The one-second samples can miss short
  transients; sink start/stop events are logged separately. Explicit seek,
  pause/resume, gap/fallback, edit and end must be distinguished from
  uninterrupted Media playback. No private media names or paths added.
- Only pure bounded arithmetic and occasional metadata reads/logging;
  no changes to accepted position calculations, drift policy, PCM mix,
  audio write loop, strict seek/promotion, standby or Proxy format/store.
  Logging overhead and Windows integration need measurement.

## Verification and delivery

Exact tested pure C++ blobs:
timelineavclockdiagnostics.h 962d10e763e49b1d81a6c357af3fc2ce81314b07
tests/previewseek/test_avclock_diagnostics.cpp 5e808aae3647ab3963e890c1762eb89294ddb745
Executed Linux g++ C++17 -O2 -Wall -Wextra -Werror -pedantic:
PASS 200022 checks.
Executed -O1 -g -Wall -Wextra -Werror -pedantic
-fsanitize=address,undefined -fno-omit-frame-pointer -no-pie:
PASS 200022 checks.
Tests: signed offsets, frame interval distance (including previous reported
timestamps), unavailable values, arithmetic overflow, one-second
throttling, forced events, randomized reference comparisons.
Pure helper tests only, not Qt integration, A/V measurement or regression
execution of the app. No Qt SDK or Windows execution in assistant
environment. Source diff reviewed. All CMake-listed source paths exist.
Verified six-file delivery Git tree/blob identities exactly match runtime.
GitHub-generated ZIP not downloaded as binary in assistant environment.
Do not merge the delivery branch.

## Targeted Windows measurements

Overlay six files on accepted 9d7c586, close running app, Run CMake,
Clean/Rebuild Release. Preserve existing Proxy and wait until Proxy
and audio cache preparation are finished. Use an existing project with
audible audio (not muted or silent) and multiple visible cuts.
1. Play continuously 60-120 seconds if project permits; include several
   adjoining/overlapping cuts, including large overlap. Avoid manual Seek
   during this continuous sample. Observe visible stutter and audible
   interruption or perceptible sync drift. If shorter, replay a few runs
   rather than changing the project solely for this test.
2. Deliberate Pause/Resume and Seek/Play near a cut as a separate short run;
   confirm no regression, expected audio epoch restart on user actions.
   Optional audio-only/gap segment with audio if available; no need to
   construct new scenarios or rerun all previous acceptance items.
3. Send Application Output including WFS-AV, WFS-HANDOFF, relevant
   WFS-SEEK/WFS-PRELOAD lines. Keep full per-run context. We will analyze
   software offsets and sustained drift-reset, count sink epoch changes
   across confirmed promoted cuts, look at time deltas/committed-frame
   lag, and distinguish expected resets from unintended interruption.
   Do not impose a new arbitrary numeric acceptance threshold before
   observing backend behavior. If stable, retain accepted clock; if
   repeated residual drift or discontinuity exists, scope a targeted fix.
   No universal gapless claim or inference of measured acoustic latency.
4. Acceptance of OPT-2.3c remains pending. Automatic Proxy preparation
   at import and visible status, then final OPT-2.3d/OPT-2 validation remain.
   Latest accepted runtime stays 9d7c586.

## OPT-2.3c boundary clock compensation candidate (2026-12-01)

User supplied d63ab64 Windows Application Output and approved scoped
Boundary Clock Compensation ("OK, tôi đồng ý"). 415 lines, 107 WFS-AV
clock samples across five Play runs. First run 81134ms wall time,
388..81305ms project; five interior cuts (two verified promotions,
three contiguous same-source cuts), unchanged audio epoch 1, no
rejected/fallback or drift-reset logged. Other four audio stops due
to Pause; first due to end. Real standby correction at timeline
31775ms, target 20614ms: initial image 833ms, +340ms player overshoot,
one stabilize-reseek, promotion-ready 1799ms, switchMs=1, first-live-frame
34ms. First promotion at 15025ms: switchMs=2, first-live-frame 53ms.
Periodic audioMinusTimelineUs samples: before first cut n14 median
-11ms range -35..22; between promotions n16 median 55.5ms range
23..91; after second promotion n48 median 137ms range 88..184.
Conservative lead = offset - max(0,frameEndUs-sourceMs*1000):
same groups medians -50.333, -7.867, +75.4165ms. Last run1 cut-before
offset +173ms. No measured acoustic lip-sync; observed step-like
software clock offset after promotions, not proof of actual output lag.

Candidate 375d84fe1c229729ba6eedec099118f97e417f89; see OPT2_3_BOUNDARY_CLOCK_COMPENSATION.md.
One bounded 1.05x video-only playbackRate pulse per verified promotion,
same healthy audio epoch before/after, no source audio output, audible
Timeline mix, current real-frame/clock evidence, forward progress.
Warmup 500ms, sample 200ms, three samples offset >=75ms AND conservative
lead >=35ms; watch <=3s, pulse <=4s, total <=7s, at least 1500ms remaining
to start and stop within 500ms of cut. Two low samples (offset <=35ms
or lead <=0), negative offset, invalid evidence, nonadvancing clock,
epoch/status/rate change or lifecycle stop restore request 1x. No
invented timeline offset, seek, resampling, or audio reset on normal
correction; actual source mapping/strict promotion preserved. Qt backend
support not universal; property readback checked, disable on mismatch.
If restoration readback fails, pause, suspend active Timeline audio,
disable compensation and require successful 1x restore before Timeline
Play; reopen app if necessary. Optional process-local
WFS_DISABLE_BOUNDARY_CLOCK_COMPENSATION=1 opt-out for A/B or recovery.
Do not claim rate readback proves backend rate or real synchronization.
Standalone C++17 tests PASS 150033 optimized and ASan/UBSan; exact
tested blobs verified. No Qt SDK/Windows execution here. Four-file
delivery-only snapshot b17bddc25e9365f89acafc70a782dd4399b2ab27 overlays d63ab64; do not merge.
Retest same continuous project, compare offsets/lead, audio epochs,
promotion counts, actual perceptual smoothness, restore to 1x through
Pause/Seek/Source Preview. No need to regenerate Proxy. Latest accepted
rollback remains 9d7c586. OPT-2.3c acceptance pending; automatic Proxy
preparation/status and final OPT-2.3d/OPT-2 checks remain.

## Final acceptance cross-reference (2026-12-01)

OPT-2.3c accepted at 47f8466 after the user's three complete runs and
explicit smooth video/audio confirmation. Earlier pending instructions
in this historical record are superseded. See OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md for
actual evidence, limitations and next scope. No runtime changes for acceptance.
