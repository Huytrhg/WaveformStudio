# OPT-2.3 - Active scrub and boundary image preparation

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Base: b9f935c135dd97f993f27f47a8f408c6c7003949
Previous candidate: c8c42dd603f55c567658b37ef1a89ad2725f327b
Latest accepted rollback: fc7ebe863180fb0f2db87015a3598084a8870456
Candidate runtime: 032ada68c35c8af4e1b0e2908fdefac77d88c82e
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/b1bfcff0fb71dff1abe8f6a18d68d971d485e797.zip
Status: Windows user reports only slight improvement; UX target not met,
not accepted. Superseded for retest by indexed proxy/persistent standby
candidate 2acfefe63a79ccf211d71069c15bc81c186d131c. See OPT2_3_INDEXED_PREVIEW_PROXY.md.

## User report and trace analysis

User reports slight, insufficient improvement with 2.3a: some clicks display
immediately, others show Loading; scrubbing across clips and overlapping
clip transitions also show Loading. No acceptance of 2.3a.
The supplied pasted Application Output has 166 lines. Counted 32 cache
lookups, all misses (includes repeated lookup at actual dispatch), zero
cache-paint-start events, 27 explicit request lines, one begin-new-source
and six begin-same-source lines. At the end the cache has five images,
10,368,000 bytes (about 9.89 MiB); the 128 MiB limit is not the bottleneck
in this sample. Seven image-ready lines, six with nonnegative requestAgeMs:
66, 71, 148, 135, 134, 117ms at timeline positions 4875, 4958, 5625, 5646,
5667, 5875ms. Corresponding actual seekAgeMs: 49, 67, 85, 86, 87, 115.
These are decoder/image-commit timings, not screen presentation latency.
At 4875ms a successful frame is followed by another same-target cycle
(requestAgeMs=-1), reblanked despite a retained exact image; no proof of
the precise caller from these logs. The effective video-plan refresh
path is one potential cause and can safely avoid a redundant paused seek.
Rapid moves around 5063..5542ms repeatedly miss passive cache; trailing
45ms debounce restarts. The visible source changes at timeline 5354ms,
with source target 0 there. Incoming media H.264 1920x1080 60fps. No
running=true automatic transition trace in this sample; user's report
establishes residual symptom but does not quantify boundary latency.
Do not publish local paths/media names from supplied trace.

## Implementation

- Add one isolated QMediaPlayer/QVideoSink preloader, no QAudioOutput.
  It does not forward raw frames to SpectrumDisplay or change primary
  player/clock/seek gate. During continuous scrub, while the existing
  trailing main seek timer is pending, work on one exact target at a time;
  keep latest desired target, do not restart in-flight job per mouse move.
  Reuse same file decoder for later scrub jobs, create fresh decoder and
  sink on changed file identity. Generation protects disconnected/queued
  callbacks. Wait for media readiness, issue paused seek, optionally prime
  after 250ms; cap total job age at 450ms scrub / 1200ms boundary in poll.
  No repeated retry of unchanged failed request. Poll and image conversion
  occur on GUI object's event loop; Qt backend performs decode asynchronously.
  No claim this removes all UI work or cold seek latency.
- Accept only known exact half-open PTS interval covering requested source
  time, matching file path/size/mtime. Convert one matching frame to image,
  cap dimensions 960x540 and image bytes 8 MiB, own CPU pixels. Pause outside
  frame callback; stale results can populate source cache but cannot display
  unless they cover latest requested time and exact source key. Final
  release still dispatches actual primary seek immediately, cancels
  preloader and retains accepted paused/running gate. Passive LRU limits
  128 MiB/240 entries unchanged; cache miss may still show Loading. Extra
  decoder surface memory and per-job conversion/copy overhead are not
  included in cache bytes and need user-machine observation.
- During running Media, look ahead at visible VideoPlan segment end within
  3000ms. Prepare actual incoming source offset of next visible video
  segment, including upper/lower reveal; no gap prerender. If exact cache
  hit already exists, use it. Pin one verified incoming image until cut
  (separate from LRU eviction); release extra decoder once boundary image
  is collected. Recheck source identity and exact PTS at boundary. Paint
  incoming source image with current Timeline effects instead of outgoing
  snapshot/black while primary performs existing seek. Bound this
  presentation to 400ms; generation prevents old expiry callbacks clearing
  newer image. Clear on existing release/reset/failure. If unprepared or
  deadline exceeded, existing bounded hold/Loading/recovery applies.
  This is real incoming image preparation but NOT standby decoder promotion:
  primary decoder still changes source, Timeline clock/audio can still pause.
  Does not guarantee no freeze, no Loading or gapless transition.
- For exact continuous same-file cuts, keep playing decoder and audio
  transport if source identity matches, outgoing end equals incoming
  sourceIn and mapped player position is inside incoming half-open segment.
  Re-evaluate clip-local animation/effects; no redundant reopen/seek.
  If overshot next segment or source discontinuity, old safe transition path.
- If effective video plan changes while paused Media, keep current image
  only if actual decoder URL/key, old/new source offset, exact player
  position and committed image interval all match, and no pending seek.
  Update segment/effects; otherwise retain normal reload. No assumption that
  all repeated same-target log lines arise here.
- Cancel preload on explicit new seek, natural transition, pause,
  effective plan change, gap/failure, leave and export. During continued
  coalesced scrub allow in-flight job to complete, latest request wins.
  Original primary gate, 350ms grace/retry, boundary hold fallback,
  accepted A/V, Snap, renderer/NV12, effects and exporter unchanged.
- New logs WFS-PRELOAD start/ready/miss (purpose, timelineMs, targetMs,
  ageMs/PTS), boundary-cached, boundary-image-used, boundary-unprepared.
  WFS-SEEK continuous-same-source-cut and plan-refresh-kept-exact-frame.
  Existing cache-paint-start is request-to-paint-start, not screen latency.
  Prepared-boundary paint clock starts at actual boundary, not preload start.

## Verification

Exact standalone tested blobs:
- timelineframecache.h (unchanged base): a78881c14414b168f70d0b36a25ac63607a40722
- timelinepreloadpolicy.h: 0614ec157aaddbe4a4aab96bbcc0a813dd719aa4
- tests/previewseek/test_preload_policy.cpp: 16a5457894833ea3936ce978684d483a0f77ffd4
Compiled and executed in Linux with g++ C++17 -O2 -Wall -Wextra
-Werror -pedantic: PASS 250,028 checks. C++17 -O1 -g -Wall -Wextra
-Werror -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer:
PASS 250,028 checks. Policy checks cover exact time/source, reported
4875ms redundant seek case, 60fps 271ms scrub, 1614ms overlap sourceIn,
latest queued job, failure suppression, lookahead, contiguous same-file
cuts, half-open intervals and 24/25/30/50/60fps matrix. Not Qt/backend,
timer, UI, audio or actual decoder tests. Qt SDK unavailable; no assistant
Windows application build, no measured preloading latency improvement.
Runtime/build files (8): CMakeLists.txt, mainwindow.cpp/.h,
timelineplayback.cpp/.h, timelinepreloader.cpp/.h, timelinepreloadpolicy.h.
Delivery exact Git tree/blob identities verified; ZIP generated by GitHub
on request, not downloaded/verified as binary in assistant environment.

## Targeted Windows validation

1. Cold play through different-file adjoining and overlapping clips without
   manually warming the lower clip. Check WFS-PRELOAD start, ready and
   boundary-image-used, correct incoming scene, whether image freezes or
   audio pauses, Loading persists or appears. Also repeat warm playback.
   Prepared frame use is not full seamless acceptance.
2. Drag through same and different clips, then release; correct final image,
   no stale scene. Check purpose=scrub ready/miss, actual cache-hit paint
   lines and requestAgeMs. Compare with earlier 66..148ms sample. Report
   whether actual response improves; no numeric guarantee.
3. Split a clip without a source discontinuity, play across cut, expect
   continuous-same-source-cut and no reopen/Loading/audio restart.
   Test different sourceIn uses ordinary verified fallback.
4. Edit timing of another clip while paused on exact unaffected frame;
   expect plan-refresh-kept-exact-frame only when eligible. Check
   Pause/Seek/Resume, gap, end, Hybrid GPU/CPU fallback, A/V and effects.
5. Observe Preview FPS/RAM/decoder contention, no slowdown or unbounded
   growth. No repeat unrelated export/Glow tests.

Next: measure actual result. If arbitrary cold clicks remain slow, evaluate
low-resolution short-GOP/all-intra indexed Preview proxy media (with correct
VFR/timestamp mapping and resource limits) or dedicated random-access decode,
not merely increasing passive cache or suppressing status text. For true
cross-source continuous playback, validate actual decoder promotion with
independent sink identity then continuous project/audio clock (2.3b/c).
Do not claim 2.3a, 2.3b, or full OPT-2 accepted before explicit user feedback.

## OPT-2.3 indexed Preview proxy and persistent standby candidate (2026-11-30)

User reports 032ada6 only slight improvement, approves Preview Proxy Media
& Persistent Dual Decoder direction. Recounted new log: 12/63 RAM hits,
51 misses, 64 images/132710400 bytes, 10 cache-paint-start samples 11..67ms
(median 19.5), 13 preload starts/8 ready 43..267ms (median 127), repeated
same-file AV1 reopen, no automatic running cut trace. 032ada6 not accepted.
New candidate 2acfefe63a79ccf211d71069c15bc81c186d131c, see OPT2_3_INDEXED_PREVIEW_PROXY.md.
One asynchronous worker builds persistent indexed MJPEG packs <=640x360:
exact known PTS/duration from same FFmpeg encode and verified packet offsets;
zero-start square-pixel progressive SDR scope, unsupported/timing/gap miss
uses original. 512MiB pack/source, 2GiB disk cache budget, 120000 frames,
16 resident sources; one job, bounded time, temp+validated publish. 128MiB
RAM cache unchanged; proxy read only presentation, actual main seek gate,
original playback/audio/Export unchanged. Exact image hit uses 180ms drag
idle debounce, final release immediate. Boundary images can come from
proxy but original decoder still reopens/seeks; no promotion/gapless.
Standby retains same valid decoder between jobs, releases after 15s idle
or on incompatible source/project/leave/export. Build may continue during
play; cancel on export/leave. Qt SDK/Windows unavailable; policy 500,523
PASS optimized and ASan/UBSan, five real synthetic FFmpeg fixtures passed,
warm HD JPEG open/read/Pillow decode median 0.66ms p95 0.864ms only, not GUI
latency. Verified eight-file delivery-only snapshot e25a41afd8c6b764dd140599b625626f25541779;
do not merge. Validate after WFS-PROXY ready, random seek, scrub, reuse,
boundary and A/V; report actual logs. Next true decoder promotion and
continuous project/audio clock still pending. Accepted rollback fc7ebe8;
full OPT-2 open.
