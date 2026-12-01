# OPT-2.3 - Verified dual decoder promotion and bounded audio continuity

Date: 2026-12-01 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Base: 1fada511707fe643f3d0c2e08047c9732d7454af
Prior indexed proxy runtime: 2acfefe63a79ccf211d71069c15bc81c186d131c
Latest fully accepted rollback runtime: fc7ebe863180fb0f2db87015a3598084a8870456
Candidate runtime: 5480e948c5588413f92e9af2610a7d0208ba2779
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/bf36f926babb19917803f5125e6b0bd30200a9f1.zip
Status: 5480e94 was the partial promotion checkpoint. OPT-2.3b ACCEPTED
on 2026-12-01 at follow-up runtime 9d7c58606682754b54093022f56306b9f300ee89 after all
three Standby Stabilization retests passed. See OPT2_DUAL_DECODER_PROMOTION_ACCEPTANCE_2026-12-01.md.
Earlier 5480e94 results and validation instructions below are historical.

## User validation of indexed proxy (2026-11-30)

User: "Cách này ổn đó, sau khi Proxy chuẩn bị xong Seek rất mượt. Chỉ có Play qua phần ranh giới bị khựng một chút. Tôi gửi log đây nhé:"
User then authorized next work: "OK, triển khai việc tiếp theo".

844-line trace recounted locally:
- Both existing packs reused: 8507 frames / 184127785 bytes / 25ms
  and 851 frames / 7070409 bytes / 9ms. Total 9358 frames,
  191198194 bytes (182.34 MiB), excluding binary indexes.
- 160 observed RAM-cache lookups, all misses; 160 logged Proxy hits,
  readMs min 3, median 4, p95 5, max 12ms.
- 158 cache-paint-start samples: min 12, median 14, nearest-rank p95 22,
  max 228ms. Two samples (224, 228ms) are repeated paints at the
  previously displayed targets after the primary decoder idle dispatch,
  not first appearances (previous samples 20 and 13ms respectively).
  Measure paint start, NOT final presentation/display latency. Two targets
  were coalesced before a paint. These counts are observed log events,
  not a universal hit-rate guarantee.
- No running=true automatic transition trace in the supplied sample.
  Residual boundary stutter is user-reported, not quantified. No new A/V
  measurements, total process RAM, final export or exhaustive checklist.
  Seek/scrub after Proxy ready confirmed very smooth by user; freeze
  2acfefe as prior tested proxy checkpoint, not full OPT-2.3 acceptance.
  Keep fc7ebe8 as latest fully accepted rollback.

## Implementation

- Boundary image readiness is now independent of decoder preparation.
  Even if the existing LRU or disk Proxy supplies the exact incoming
  image, prepare the actual next visible segment decoder within existing
  3s lookahead and 1200ms job deadline. Pin the verified decoded image,
  retain the paused decoder and recheck the request at the cut. Exact
  contiguous same-source fast path remains. No third decoder.
- New timelinehandoffpolicy.h: promotion requires matching boundary
  request/source identity (path,size,mtime, expected URL), usable media,
  player paused, player position exactly target, actual valid private
  sink frame with same start/end PTS as prepared CPU image, explicit
  known half-open interval covering target, target inside incoming
  segment/source duration. No proxy/nearest-frame unlock. Stale or
  unprepared evidence => existing safe beginAt fallback, bounded image
  bridge/seek gate/retry, not automatic success.
- Each QMediaPlayer retains its own QVideoSink. MainWindow switches active
  player and sink callback, invalidates old callback generations and
  binds player state signals through a stable MainWindow facade. Existing
  frame processing/conversion/pacing callback body is unchanged.
  Commit the verified owned CPU image of the incoming actual decoder
  with its metadata and reset PTS pacing baseline; no extra conversion
  for this promotion and no new GPU readback. Then play the incoming
  player without reopening, seeking or reattaching its video output.
  Pause outgoing player, detach source audio, transfer its ownership
  to the standby, retain for compatible reuse (existing 15s idle cap).
  Existing 128MiB RAM LRU plus prepared image and decoder resources;
  actual process RAM/decoder contention need Windows observation.
- MainWindow forwards current generation position/duration/play state/
  source/status/seekability signals; ProjectController consumes stable
  facade instead of a fixed player pointer. Project snapshot still
  reads actual active original-media source and Timeline mapped source
  position. On leave Timeline, pause and attach original QAudioOutput
  to current player while Timeline mode is still active, restore mute
  and Source Preview state. Standby released on leave/export/plan change/
  gaps/end according to existing lifecycle. Source-mode and save/load
  require regression testing. Project schema and exporter untouched.
- Successful promotion stays in Media and does not suspend TimelineAudio.
  Existing project mapping and drift correction retained. Allow normal
  audio sync during transient non-playing/stalled incoming startup
  only within a 250ms grace after promotion. No unconditional audio
  continuation on unprepared cuts; beyond grace normal policy applies.
  This is bounded audio-sink continuity on verified promotion, NOT a
  new independent project/audio master clock or a guarantee of gapless
  playback. Clock remains derived from current player; startup can
  still freeze/lag, fallbacks still pause audio. Further continuous clock
  work depends on measured Windows behavior.
- Paused-prime recovery: after original 250ms seek grace, at most two
  primes. Stop a missed prime on >100ms moving player overshoot, missed
  segment/window or 350ms prime age, pause and reissue original target
  with a new gate generation, preserve explicit Proxy presentation
  where available. After last prime no further Play, retain original
  overall 15s deadline and failure handling. Gate file and running
  recovery unchanged. This bounds previous paused-decoder runaway,
  not a promise every cold seek will succeed.
- New logs WFS-HANDOFF promoted (timelineMs,targetMs,ptsUs,switchMs),
  first-live-frame (elapsedMs), rejected (not-prepared or decoder-not-exact,
  clock/PTS/status/matching), fallback, startup-grace-ended; WFS-SEEK
  paused-prime-reseek and pausedPrimeAttempts. switchMs measures
  code execution through play request, not actual screen transition.
  No private paths added in new logs. Indexed proxy format, generation,
  storage and read path byte-for-byte unchanged, so no regeneration.

## Verification and delivery

Standalone C++17 policy tests verified exact Git blobs:
- timelinehandoffpolicy.h: ac92deb333f1030a9cf140f689b2954d7d39c648
- tests/previewseek/test_handoff_policy.cpp: 856214bbb45e1b01695e91615a2c4dac74f40e63
g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic: PASS 256037 checks.
g++ -std=c++17 -O1 -g -Wall -Wextra -Werror -pedantic
-fsanitize=address,undefined -fno-omit-frame-pointer -no-pie:
PASS 256037 checks. 24/25/30/50/60fps exact interval matrix, request/
sink/clock identity, exclusive end and overflow, bounded audio grace/
paused prime decisions. Pure policy checks only, not Qt playback.
Source review confirms original frame callback processing body identical;
proxy store/policy, original gate, audio engine, renderer, export,
project schema unchanged. Checked all CMake-listed source/header/UI
paths exist in candidate tree. Qt SDK absent; no full Qt or Windows
build, ownership/signal lifecycle execution, audio continuity or latency
measurement performed by assistant. Exact nine-file runtime/build
delivery tree verified against published runtime. GitHub-generated ZIP
not downloaded/verified in assistant environment. Delivery tree only;
never merge into development.

## Targeted Windows validation

Overlay all nine changed/new files on 2acfefe, close running app,
Run CMake, Clean/Rebuild Release. Existing proxy should report ready
reused=true. Do not rebuild proxy unless invalidated by actual source
metadata changes or eviction.
1. Play through adjoining and overlapping different-source clips from
   at least 3-4s before boundary (and reveal lower track, including
   nonzero Source In), repeat in reverse sequence/return to prior file.
   Expect WFS-PRELOAD start/ready even when boundary-ready proxy exists,
   then WFS-HANDOFF promoted and first-live-frame. Observe visible
   cut and audio; send those logs. If rejected/fallback send exact
   reason and related WFS-SEEK. A prepared image alone is not pass.
2. Split same file into contiguous clips; no reopen or seek at cut;
   short clips or unprepared/unsupported sources retain bounded fallback.
3. Random Seek/Scrub after existing proxies ready, release/Resume,
   confirm correct images and continued responsiveness. Exercise paused
   seek/recovery (no runaway decoder behind Loading, no stale image).
4. Check Keyframes/Spectrum/Glow/Bokeh and obvious A/V continuity
   across promoted cuts; CPU fallback and Hybrid GPU as convenient.
5. Leave Timeline Preview after a promoted cut, play/seek original
   Source Preview, save/reopen project, verify correct media and position;
   pause, project reset/replace and short export smoke if convenient.
   Observe playback/RAM; no extra unrelated benchmark requested.
6. Report promoted/rejected/fallback counts, switchMs and first-live-frame
   elapsedMs, whether cut/audio perceptibly stutter. Measure actual
   audio/clock drift if needed before proposing a new independent clock.

Next (updated 2026-12-01): preserve accepted 9d7c586 and review the need
for an independent continuous project/audio clock from actual evidence.
Automatic proxy preparation at import and visible progress/status remain
open. Full OPT-2.3 and OPT-2 are not yet accepted; final export/transport/
cancel/validation/safe saving criteria remain. Preserve earlier fc7ebe8
rollback and user-confirmed 2acfefe proxy behavior.

## OPT-2.3 standby stabilization candidate (2026-12-01)

User reports six promotion checklist items nearly complete; small overlaps
transition smoothly and correctly, large overlaps stutter before the correct
scene. Full 5480e94 acceptance withheld. Actual trace: timeline 15025ms,
target source 11578ms, exact frame [11544867,11578234)us ready after 526ms.
At promotion decoder clock 11711ms (+133ms), sink PTS 11778433us (+233566us
relative to prepared PTS), source matching=true. Strict rejection correct;
fallback reopened source, prepared image paint-start 58ms, primary gate
released at 381ms (seekAge 316ms). These are log timings, not display latency.
User approved scoped standby stabilization.
Candidate 9d7c58606682754b54093022f56306b9f300ee89; see OPT2_3_STANDBY_STABILIZATION.md. Queue pause immediately after
capture, separate fallback image from actual promotion-ready evidence, sample
exact paused clock and sink for 60ms, correct via paused exact seek up to two
times (700ms per attempt), 2600ms overall stabilization deadline. Initial
boundary acquisition 1200ms and lookahead 3000ms unchanged; boundary-only
moving prime delayed to 400ms. Revalidate stable evidence through polling and
at cut, invalidate stale queued pauses. Scrub, original strict promotion
gate, indexed Proxy format/store, main transport/audio/renderer/export unchanged.
Pure policy checks 250050 PASS optimized and ASan/UBSan; exact tested blobs
verified. Qt SDK absent, full Windows build and observed cut not yet tested.
Delivery-only snapshot d78efb4e409bfc39a5c1a20d5bc1809862d21a67 contains exactly four changed/new
runtime/build files versus 5480e94. Do not merge delivery. Retest large overlap
and brief small/adjoining overlap plus Seek/Resume regression. No proxy rebuild.
Prior tested checkpoints 2acfefe (proxy) and 5480e94 (partial promotion);
latest fully accepted rollback fc7ebe8. Independent clock, automatic proxy
preparation/status and final OPT-2.3/OPT-2 checks remain open.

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
