# OPT-2.3a - Immediate Seek dispatch and bounded exact source frame cache

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Base: fca96412f2285d4a0a096e0499e10ac8ecf2c6de
Accepted runtime / rollback: fc7ebe863180fb0f2db87015a3598084a8870456
Candidate runtime: c8c42dd603f55c567658b37ef1a89ad2725f327b
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/92b646f2f66d479819186202a74e6a6af0290383.zip
Status: user reports only slight improvement; UX target not met, not accepted.
Superseded for retest by active image preload 032ada68c35c8af4e1b0e2908fdefac77d88c82e.
See OPT2_3_ACTIVE_PRELOAD.md.
See OPT2_3_INSTANT_SEEK_SEAMLESS_PLAYBACK.md. No active decoder prefetch or gapless boundary implementation
in this first stage.

## Implementation

- Separate TimelineWidget scrubRequested (mouse move) from seekRequested
  (press/release). Single click, keyboard jump, slider release and final
  scrub release dispatch immediately instead of waiting 45ms. Intermediate
  drag events retain the existing 45ms trailing debounce for uncached seeks,
  and the latest target wins. Repeated same target avoids a redundant
  restart; release flushes any pending request. Existing seek generation,
  source matching, retry limits and fallback retained. Ready same-source
  seeks call tick immediately after beginAt; changed sources use existing
  asynchronous loading path.
- timelineframecache.h: pure C++17 bounded LRU of immutable source-image
  payloads. Exact half-open interval startUs <= targetMs*1000 < endUs, with
  overflow guards; known start/end only. No nearest-frame approximation
  or inferred end; source key is exact project path, size, mtime. Up to
  128 MiB of image payload and 240 images. At 960x540 32bpp approximately
  64 images; not the whole Timeline. 60fps input paced to 30fps can have
  legitimate cache holes. File stats checked at seek/source changes, not
  every frame. Not a content hash; external in-place edits preserving
  metadata are not detectable. Cache cleared on mode exit/entry and
  effective video-plan changes, retained on pure effect edits.
- Admit actual committed images only from accepted Media phase, expected
  decoder URL/key and plausible PTS/player clock. Remember the first image
  after actual seek release and later committed images. No new frame maps
  or GPU readbacks. Deep copy the existing converted/downscaled CPU image
  on admission to avoid retaining backend-mapped decoder buffers. Hits
  share immutable QImage values; cache byte limit excludes current display,
  temporary copy, metadata and other app/decoder allocations. Extra copy
  cost and total process RAM require Windows observation. Source attribution
  uses the accepted QMediaPlayer/commit gate; independent decoder identity
  is future scope.
- On explicit Seek with exact cache hit, SpectrumDisplay uses an independent
  timelineSeekImage for presentation while timelineBlank remains true for
  transport. Never assign cached data to videoImage, committed PTS,
  QVideoSink, pacing state or seek gate. Existing video fitting, animation,
  shared effect/spectrum paths, GPU still readback and Qt fallback render
  the correct source image at requested project time. Audio remains
  suspended and Play waits for actual decoder readiness. Cache hit does not
  bypass real seek or change audio clock. Clear presentation on normal
  decoder release/new seek/gap/end/failure/leave. Existing natural boundary
  hold and running recovery unchanged. Cache miss retains truthful
  Loading/Seeking behavior; no guarantee of zero latency.
- WFS-SEEK frame-cache: hit, timelineMs, targetMs, entries, bytes,
  requestAgeMs. WFS-SEEK cache-paint-start: targetMs, imagePtsUs,
  requestToPaintStartMs (not actual screen presentation). WFS-SEEK
  committed-preview-image-ready now includes requestAgeMs for explicit
  Seek; measures decoder readiness, not display latency. A synchronous
  real frame may win before any cache paint. Intermediate requests may be
  coalesced before painting; logs not a promise of every intermediate
  frame displayed. No paths or media pixels logged.
- Runtime/build files (8): CMakeLists.txt, mainwindow.cpp/.h,
  timelineplayback.cpp/.h, timelinewidget.cpp/.h, timelineframecache.h.
  No change to timelinepreviewseek.h, timelineboundaryhold.h, audio engine,
  VideoPlan, effects, exporter, native presenter or project schema.

## Verification

Exact standalone tested blobs verified in runtime tree:
- timelineframecache.h: a78881c14414b168f70d0b36a25ac63607a40722
- tests/previewseek/test_frame_cache.cpp: a175f27fe8b2f9533e8c37d1d8c2ef565c1825a9

g++ C++17 -O2 -Wall -Wextra -Werror -pedantic: PASS 150,653 checks.
g++ C++17 -O1 -g -Wall -Wextra -Werror -pedantic
-fsanitize=address,undefined -fno-omit-frame-pointer: PASS 150,653 checks.
Tests cover precise interval/overflow/unknown PTS, different sources,
size/mtime changes, skipped frame holes, LRU and byte/count bounds,
duplicate/rejected entry behavior, shared payload lifetime, 32 seek
decision combinations, deterministic 50,000-operation reference model.
These are pure policy tests, not Qt paint/decoder/gesture tests. Existing
recovery and hold gate files unchanged; no claim of re-running their
historical checks. Added Qt clickAndScrubUseSeparateSeekSignals test in
tests/clipproperties/tst_timelineclipproperties.cpp; Qt SDK unavailable,
not run. No independent full application build or Windows performance test.
Delivery archive tree/blob identities verified; GitHub binary ZIP is
generated on request, not downloaded in assistant environment.

## Windows acceptance checklist (2.3a)

1. Clean/Rebuild Release. Same project/media. Click ruler at several times,
   including zero and near clip edges, verify correct scene, no persistent
   Loading or stale scene. A cold uncached seek may still take time.
2. Play a short section, pause, revisit recent positions and repeated
   exact targets. Verify cache hits feel faster, correct raw scene and
   effects/keyframes at requested time. In Application Output look for
   WFS-SEEK frame-cache hit=true and cache-paint-start. No requirement
   that every nearby timestamp hits, particularly paced 60fps media.
3. Drag Playhead rapidly in both directions, across clips; release at
   distinct final time and verify final correct frame, no late old scene,
   Resume from that location. Cold cache misses use existing decoder.
4. Repeat cross-source Seek and overlap reveal, trimmed clip, real gap/end,
   project edit/relink and leave/re-enter Timeline Preview as convenient.
   Confirm no wrong source/previous project cache. Existing natural
   transitions remain as accepted fc7ebe8, not expected gapless yet.
5. Check current keyframes, Spectrum/Glow/Bokeh and obvious A/V alignment
   after Pause/Seek/Resume in Hybrid GPU and CPU fallback. Confirm normal
   playback still smooth and Snap/Shift unchanged.
6. Observe logs for cache bytes <= 134217728 and entries <= 240. Report
   any RAM growth or slowdown and sample hit/miss/commit timing lines;
   not a full benchmark or a required numeric FPS threshold.

Record user-reported outcomes separately from policy assertions. Do not
accept candidate automatically or advance to 2.3b before feedback.

## OPT-2.3 active image preload candidate (2026-11-30)

User reports c8c42dd improves Seek only slightly; Loading remains on cold
clicks, scrub and overlap. Not accepted. Supplied trace has 32 cache
lookups, 0 hits, 5 images (10,368,000 bytes), six request-to-image-commit
samples 66..148ms, duplicate same-target 4875ms wait. No automatic running
boundary trace; do not infer measured boundary latency. See OPT2_3_ACTIVE_PRELOAD.md.
New candidate 032ada68c35c8af4e1b0e2908fdefac77d88c82e: one isolated video-only decoder prepares exact
latest scrub target while main debounce pending, and next visible segment
within 3s lookahead. Keep actual primary seek/commit and A/V path; exact
incoming image may bridge natural cut up to 400ms, but primary still
reopens/seeks and may freeze or pause audio. Not decoder promotion/gapless.
Contiguous same-file source offsets can continue without seek; eligible
paused plan refresh retains exact image. Strict source/PTS, one in-flight
job, latest queued, bounded 450ms/1200ms deadlines, 128MiB LRU plus one
pinned image (extra decoder resources not counted). Pure policy tests
250,028 PASS optimized and ASan/UBSan, exact blobs verified; Qt/Windows
application and timing not assistant-tested. Accepted rollback fc7ebe8.
Delivery-only snapshot b1bfcff0fb71dff1abe8f6a18d68d971d485e797 contains eight verified runtime/build
files relative to c8c42dd; never merge delivery tree. Validate actual
preload start/ready/use, scrub, same-file cuts and A/V before promoting
decoder. Evaluate indexed Preview proxies for cold random access if needed.
Full OPT-2 remains open; Keyframes/Animation/A/V prior user report preserved.
