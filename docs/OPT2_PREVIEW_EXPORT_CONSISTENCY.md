# OPT-2 - Preview / Export Consistency

## OPT-2.0: initial audit, not a renderer patch

Started 2026-11-29 from hotfix commit
fb9ed0131afaeeb5756cbb5fe1c4d84d52f5a74f.
This checkpoint records inspected source differences and acceptance criteria.
It does not yet change renderer behavior or claim that OPT-2 is complete.

Agreed goal: align effects, colors, animation and audio response. GPU export
acceleration belongs to OPT-3 and must not replace this goal.

## Source inspected at the pinned checkpoint

- mainwindow.cpp, SpectrumDisplay constructor, setBands(),
  setTimelineEffectLayers() and paintEvent().
- timelineexportframes.h, FrameComposer::compose() and response().
- timelinevisualsettings.h, spectrumClipSettings().

The findings below describe those source paths, not measured visual errors on
user media. Keep timing parameters and actual timer delivery distinct.

## Concrete differences to address

| Area | Preview path | Export path | Required work |
|---|---|---|---|
| Spectrum smoothing cadence | motionTimer requests 16 ms and applies fixed coefficients on every tick. | response(rate, 30) adjusts coefficients using the export fps. | Define and share a time-based response model; test across output rates and Preview pacing. |
| Dancing Particles smoothing | Mode 4 uses attack 0.34 and release 0.22. | The Spectrum loop uses attack 0.52 and ordinary release 0.32 for this mode. | Share mode-specific coefficients rather than maintain independent copies. |
| Peak hold | peakTicks is assigned 8; its comment assumes 33 ms, but the timer interval above is 16 ms. | Hold is rounded from fps * 0.264. | Express hold/decay in time units. Eight nominal 16 ms ticks are about 128 ms, not 264 ms; this is not a measured runtime duration. |
| Multiple Spectrum layers | paintEvent passes the same smoothed bands and peakLevels to each layer. | FrameComposer stores separate Memory per clip ID. | Define per-clip state ownership/reset so overlapping modes do not inherit another layer's response. |
| Background/color comparison | paintEvent initially fills #101114; blank-timeline handling explicitly uses black. | FrameComposer initializes output to black. | Audit the final painted content/letterbox path before deciding a color change; an initial fill alone does not prove the final visible pixels differ. |
| Geometry/rendering | Single Bars/Dancing Particles can use the existing D3D11 path; multiple layers use SpectrumRenderer. | Spectrum layers use SpectrumRenderer on CPU. | Compare geometry, alpha, gradient and glow separately from timing. Preserve native Preview stability. |

A useful piece already shared is spectrumClipSettings(): gradientPhase and
curvePhase are calculated from the supplied clip time. Do not describe every
Spectrum animation as wall-clock-based or replace this shared mapping needlessly.

The Export envelope code is updated at output-frame cadence, while Preview
setBands() updates envelopes on its input callbacks and motionTimer updates the
displayed bands separately. Matching one coefficient alone will not guarantee
matching response, particularly at clip starts, discontinuities or different fps.
Overlay clocks, color conversions and keyframe behavior still require a fuller
audit before a patch can claim to cover them.

## Proposed implementation order inside OPT-2

1. Establish the same clip-local/project-time conventions and shared response
   parameters. Specify seek, pause, replay and effect-boundary reset behavior.
2. Share envelope/peak state rules and mode-specific settings; cover individual
   Spectrum clips and overlapping clips. Avoid relying on callback counts.
3. Align remaining overlay timing, geometry, opacity, gradients and color paths.
   Do not force the fast native Preview path off just to hide differences.
4. Run paired visual/timing checks and export/Cancel regression tests. Accept
   each scoped patch only after the user's Windows feedback.

These are substeps of the agreed OPT-2, not a replacement five-OPT roadmap.

## Comparison cases and feedback needed

Use the existing 855-frame project as the performance baseline. Do not repeat
the three encoder benchmarks merely to validate this documentation-only step.
Prepare a short reproducible comparison project containing the following cases:

| Case | Exercise | Report |
|---|---|---|
| A: static appearance | One Spectrum mode at a time: Bars, Lines, Circular, Filled, Dancing Particles. Test solid color/gradient, glow, opacity; compare CPU Preview, normal GPU Preview where supported, and exported MP4. | Mode/settings and paired images at the same project timestamp; identify shape, position, color or glow differences. |
| B: temporal/audio response | Transient-rich audio; peak hold; animated gradient; play, pause, seek away/back, replay. Add the audio-reactive overlays used in the real project. | A short Preview recording and matching exported segment, with exact timeline timestamps and the perceived difference. |
| C: scheduling/state | Two overlapping Spectrum clips with different modes/settings; effect in/out boundaries; a video gap and an animated transform. | Whether effects appear/stop at the expected positions and whether one layer or seek inherits stale state. |

Provide the .wfsproject when practical so clip properties and keyframes are
reproducible; media is not embedded in that file. A screenshot of the Preview
must identify the timestamp, canvas size and CPU/GPU mode. The current release
log already establishes 1920x1080/30 fps, Qt 6.12.0 and the three encoder results.

For static appearance compare the same canvas region at a common size, excluding
workspace/HUD. For audio-reactive motion use sequential playback from the same
start, not only two independently paused frames: history/seek behavior is itself
under test. H.264 screenshots are not a bit-exact pixel reference. A future
lossless/internal-frame harness should isolate renderer differences from codec
compression and video-player color conversion.

## Exit criteria

- Shared timing/state rules behave consistently on replay, pause/seek and clip
  boundaries; no unintended movement while Timeline playback is paused.
- Matching intended geometry, placement, opacity, gradient and effect behavior
  at the same timeline time. Remaining CPU/GPU rasterization or codec deviations
  must be explicitly measured/documented, not silently called identical.
- Audio response and peak duration are not dependent on chosen export fps or
  incidental Preview callback frequency.
- CPU medium/veryfast and QSV export, bounded transport, Cancel, A/V timing,
  output validation and safe saving continue working.
- The user accepts the Windows visual and interaction results. Only then mark
  OPT-2 complete and move to OPT-3.

## OPT-2.1b implementation follow-up (2026-11-30)

OPT-2.1a was accepted at dc0d8b0. The first OPT-2.1b candidate is
implemented from 0f7596a: common fixed project-time Spectrum grid,
per-clip response and timed Peak Hold. See OPT2_1B_SHARED_SPECTRUM_STATE.md
for source audit, scope, limitations, exact standalone tests and Windows
validation. The initial audit above is historical; the request for a
Preview recording is superseded by the user's constraint against
recording while the app runs. Use short observations or paired still
images if necessary. No complete OPT-2 consistency claim yet.

## OPT-2.1b acceptance (2026-11-30)

User confirmed basic Bars consistency on a506d35 and subsequently passed
all six Spectrum Sensitivity checklist items on 2854e77, explicitly accepting
OPT-2.1b. See OPT2_1B_ACCEPTANCE_2026-11-30.md. Shared Spectrum state and
response speed are accepted for the tested scenarios. The original audit and
comparison cases above remain historical/planning references; do not repeat
completed tests without new evidence. Continue with the remaining OPT-2
source audit of non-Spectrum audio-reactive envelopes, clocks, geometry,
opacity, gradients, glow/color and animation/keyframes when authorized.
No claim of complete OPT-2 acceptance, bit-exact raster parity, or newly
measured export performance. OPT-3 remains pending.

## Shared overlay timing/response follow-up (2026-11-30)

After OPT-2.1b acceptance, the user authorized the remaining OPT-2 work.
See OPT2_SHARED_OVERLAY_TIMING.md for the first implementation, decisions and tests.
Seven scheduled Timeline overlay types now consume common per-clip energy
and clip-local clocks. This does not claim CPU/GPU raster equivalence.
User Windows validation pending. Preserve accepted 2854e77 baseline.

## Shared Overlay Timing & Response acceptance (2026-11-30)

User confirmed all six Shared Overlay Timing & Response checklist items
on runtime 6b067bfaa75b0dc977781bfbc95cfaf63c485e5b. See
OPT2_SHARED_OVERLAY_ACCEPTANCE_2026-11-30.md. This closes the shared overlay timing and response
checkpoint for the reported scenarios, not full OPT-2. Preserve 6b067bf
as latest accepted runtime; earlier OPT-1 and OPT-2.1a/b acceptance remain.
Next audit geometry/placement, opacity, gradient/glow/color, remaining
keyframe/animation and A/V alignment on exact current HEAD when authorized.
Keep the original OPT-2 exit criteria; no duplicate tests solely to close
this checkpoint and no claim of new benchmarks or pixel-identical output.

## Visual Consistency first implementation (2026-11-30)

The user authorized Visual Consistency and specifically requested faithful
Dancing Particles Preview because the old simplified GPU rendering made
adjustment difficult. See OPT2_VISUAL_SPECTRUM_SHAPES.md. Shared Bars/Particles geometry and
colors, normalized Timeline 1080p design units, analytic rounded GPU shapes,
black letterbox and fitted Edge Glow area are implemented. Preserve existing
native presentation and accepted timing/state. This is a first scoped visual
patch, not complete visual parity or OPT-2 acceptance. Windows shader,
visual, playback and QSV comparison pending. Edge Glow gradient/phase,
Bokeh GPU raster, other fixed pixel details and A/V checks remain open.

## Visual Consistency visibility hotfix (2026-11-30)

User reports Bars/Dancing Particles invisible after cf11cb3 while other
modes normal. Reproduced shared geometry callback removal by Qt's empty
emit macro and renamed callback in both new shape headers. Geometry
regression suite with macro now passes both optimized and ASan/UBSan.
See OPT2_VISUAL_SHAPES_QT_EMIT_FIX.md. Corrected Windows visibility check pending, followed by
existing Visual Consistency checklist. No new shader or timing changes;
6b067bf remains accepted rollback boundary.

## Visual Consistency shared-shapes acceptance (2026-11-30)

User confirms visibility restored in Hybrid GPU and CPU fallback on
a1acc6e2a54e878e8a327c93f9f388037e71cfaa, and all six prior Visual
Consistency checklist items OK. See OPT2_VISUAL_SHAPES_ACCEPTANCE_2026-11-30.md. This accepts the
shared Bars/Dancing Particles geometry/colors, corrected visibility and
reported visual/playback/QSV scenarios, not full OPT-2. Preserve accepted
runtime a1acc6e. Remaining Edge Glow gradient/phase, Bokeh GPU raster/lag,
other pixel-size details and keyframe/A/V/end-to-end exit criteria require
scoped review when authorized. No new performance or pixel comparison
measurements. No new runtime changes in acceptance update.

## Edge Glow & Bokeh visual candidate (2026-11-30)

User authorized the next Visual Consistency patch after accepting a1acc6e.
See OPT2_VISUAL_EDGE_GLOW_BOKEH.md. Edge Glow GPU samples the same cached premultiplied
Qt reference texture and inverse rotation/fit, preserving all stops and
existing screen blend. Timeline Bokeh composites shared cached sprites and
scene into existing Qt background; replaces stale circular GPU overlay
readback. Source circular GPU Bokeh remains. No change to accepted Spectrum
geometry/timing, NV12, seek/native presentation or export transport.
Standalone math tests pass; Windows Qt/D3D11 visual/latency/performance
validation pending. No measured pixel equivalence or complete OPT-2 claim.

## Edge Glow & Bokeh Visual Consistency acceptance (2026-11-30)

User confirms all six final checklist items passed on
bd6a76047a235079d04295774db9224122640ec7 and requests acceptance.
See OPT2_EDGE_GLOW_BOKEH_ACCEPTANCE_2026-11-30.md. This accepts the shared Glow texture/rotation
and Bokeh sprite scene/current-frame Timeline routing for the reported
visual/playback/QSV scenarios. No new numeric performance, GPU counters,
cache upload measurements, pixel comparison or assistant-run Windows
integration tests. Freeze bd6a760 as accepted runtime. Remaining OPT-2:
review other Qt Spectrum fixed-pixel details as warranted and keyframe/A/V,
CPU medium/veryfast/QSV export, Cancel, bounded transport, validation and
safe-saving exit criteria. Reuse prior evidence; no unnecessary repeat
benchmarks or regression work. Full OPT-2 is not yet accepted. This update
changes documentation only.

## Filled & Lines Soft Glow optimization candidate (2026-11-30)

User reported strong Filled Waveform stutter with Glow even at 3% and
explicitly authorized the fix. Candidate runtime: 69c4a3f09f1718b5e5daa5bb9c1f4c5081613e45.
See OPT2_FILLED_LINES_GLOW.md. Shared Qt Lines/Filled full-canvas blur now
uses exact sliding-window sums, reusable per-thread buffers and combined
Glow/Intensity/Opacity applied once at composition. No changes to shape,
blur radius, FFT/state, other visual paths, NV12, native Preview or export
transport. Standalone 6,069,910 checks pass optimized and ASan/UBSan with
verified blob hashes. Qt integration test added but not run; no Windows
FPS/visual/Export claims. User Windows validation pending. Accepted rollback
runtime remains bd6a760; full OPT-2 remains open. Delivery-only archive tree
52b7d46a3646b4e423ef4d1ca2d52bf4b3ebf8cd contains exactly the three runtime/build files
CMakeLists.txt, spectrumrenderer.h and spectrumglowblur.h, verified against
candidate blobs. Never merge the delivery tree into development.

## Filled & Lines Glow Optimization acceptance (2026-11-30)

User confirms all seven final Windows checklist items passed on
69c4a3f09f1718b5e5daa5bb9c1f4c5081613e45 and requests acceptance. See
OPT2_FILLED_LINES_GLOW_ACCEPTANCE_2026-11-30.md. Filled Glow 0%/3% smoothness,
Glow 10/50/100 strength, Radius/Intensity, Lines smoothness, QSV 1080p30
visual comparison and Pause/Seek/Resume without Loading all passed by
user report. No new numeric FPS, paint timings, utilization, export-time,
pixel differences or A/V measurements; historical standalone tests and
unrun Qt test status unchanged. Freeze 69c4a3f as latest accepted runtime;
bd6a760 remains earlier Edge Glow/Bokeh checkpoint. Base 3c44134 adds
Waveform Lines Doc.md but has identical runtime blobs; retain that document
unchanged and review it when relevant, not as automatic implementation scope.
Documentation only. No new ZIP or repeated checklist needed. Full OPT-2
remains open: audit residual visual details only as warranted and review
keyframes/animation/A/V and final CPU medium/veryfast/QSV, bounded transport,
Cancel, output validation and safe saving. Reuse prior evidence, target
missing evidence and await authorization of further work.

## Timeline overlap handoff and thin clip borders candidate (2026-11-30)

User reported persistent Loading Timeline clip when Play crosses the end of
a foreground clip and reveals an overlapping lower clip, and requested thin
vertical clip borders. Candidate runtime: 0ff628ea3a7c865ef4063f949b25094d57429615.
See OPT2_TIMELINE_OVERLAP_HANDOFF.md. The VideoPlan already selects the correct
lower source offset. Keep the strict paused image gate; running Waiting
phase now has brief exact-seek grace, bounded fresh current-frame catch-up
(up to 250ms of source time) and up to two original-target retries within the
existing total load deadline. This is not gapless/frame-perfect switching.
Remove 4px end strips, preserve 1px outline and trim hit areas. Exact tested
gate/test blobs pass 40,158 checks optimized and ASan/UBSan; Qt/Windows
integration and actual overlapping playback are not assistant-validated.
No changes to accepted Spectrum/Glow, NV12, native presentation, VideoPlan,
export or project schema. User Windows validation pending; latest accepted
runtime remains 69c4a3f. Delivery-only snapshot 118a08d6c2cfcf7f50f71ae41a86b76634bf42fe
contains exactly four verified runtime files: timelineplayback.cpp/.h,
timelinepreviewseek.h and timelinewidget.cpp. Do not merge delivery tree.
Prioritize these two reported issues before remaining OPT-2 work; full OPT-2
is still open. If Loading persists, request existing WFS-SEEK trace around
clip transition, not screen recording or repeated unrelated benchmarks.

## Timeline overlap handoff and thin clip borders acceptance (2026-11-30)

User confirms all seven final checklist items on 0ff628ea3a7c865ef4063f949b25094d57429615.
See OPT2_TIMELINE_OVERLAP_ACCEPTANCE_2026-11-30.md. Persistent Loading/manual-seek issue resolved in reported
cases, thin borders accepted, but brief Loading at clip boundaries remains
and affects perceived smoothness. User requests smoother transitions and
Snap always enabled with button hidden. Acceptance is qualitative, not
measured latency or gapless/frame-exact claim. Latest accepted runtime
0ff628e; previous 69c4a3f. Keep strict paused gate and existing recovery,
trim hit areas, accepted rendering/export paths. Further UX/Snap changes
are a separate scope pending validation. Full OPT-2 remains open.

## Brief boundary Loading and always-on Snap candidate (2026-11-30)

After accepting all seven Timeline overlap/thin-border items on 0ff628e,
user reported transient Loading flashes at automatic clip boundaries and
requested Snap always on with toolbar button removed. Candidate runtime:
3d4f391205ed57ee88667bfd57af673f285db6d0. See OPT2_BOUNDARY_HOLD_ALWAYS_SNAP.md.
One-off outgoing Qt composition snapshot (max 960x540) bridges automatic
running Media-to-Media Waiting for at most 400ms after capture, with no
new decoder, GPU readback or per-frame copying. Independent of incoming
image metadata; strict gate, bounded recovery, timeout, project-time and
audio handling unchanged. Clear on pause/seek/release/gap/end/error/new
request; retries cannot extend hold. May briefly freeze, audio may pause,
Qt/native raster or resize/HUD may differ; not gapless or measured lower
decoder latency. Long waits remain visible. Snap always on for Move/Trim,
button removed; Shift bypass and exact numeric edits retained. Prior thin
borders and accepted rendering/export paths preserved. Standalone policy
4,064 checks PASS optimized and ASan/UBSan (verified exact blobs); Qt
snap test updated but not run, Windows validation pending. Accepted rollback
runtime remains 0ff628e. Delivery-only tree 63ec310edaa6d2732af242175b6958128dc73e5c
contains exactly eight verified runtime/build files. Never merge delivery
snapshot. Full OPT-2 remains open; validate this scope first.

## Running clip handoff clock recovery candidate (2026-11-30)

User rejected the 3d4f391 transition result: first two cold plays stuck
at the upper/lower clip boundary; after scrubbing, brief Loading remained.
Trace at Timeline 28467ms, target source 1614ms: running prime with no
committed image at wait 155ms, two retries, 201 committed images after
7167ms while Timeline stayed frozen and player reached 7383ms. Manual
paused seek then committed the correct 1600000us frame at 253ms. See
OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY.md. New candidate fc7ebe863180fb0f2db87015a3598084a8870456:
350ms exact-seek grace before running prime; fresh committed known-PTS
frame lag up to 100ms from frame end, still within prior 250ms forward
window and half-open segment bounds. Strict paused gate unchanged.
Measure retry grace from actual prime; after two failed retries, stop
running and perform original-target paused seek within existing deadline.
Do not call fallback an automatic transition pass. Same-target scrub can
interrupt moving wait. No decoder prefetch, GPU readback, or unconditional
unlock. 400ms hold and always-on Snap retained from previous candidate;
Snap not separately confirmed in this report. Exact standalone policy
and test blobs verified: 342,938 checks PASS optimized and ASan/UBSan.
No assistant-run Qt or Windows build/playback. Latest accepted runtime
remains 0ff628e. Verify cold transitions twice before scrubbing, then warm
transition and paused seek; report trace if needed. Delivery-only archive
ea89fc9233144bf9eeb0cf886f44888a3c58957e contains exactly three runtime files relative to 3d4f391:
timelineplayback.cpp/.h and timelinepreviewseek.h. Do not merge delivery
tree. Full OPT-2 remains open; no claim of gapless playback.

## Running Handoff Clock Recovery acceptance (2026-11-30)

User explicitly confirms all six final Windows checklist items on
fc7ebe863180fb0f2db87015a3598084a8870456. See OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY_ACCEPTANCE_2026-11-30.md.
Both Cold Playback runs, Warm Playback, no persistent Loading/manual
Playhead intervention, boundary Pause/Seek/Resume and always-on Snap
with hidden button and Shift bypass passed by user report. The earlier
3d4f391 transition failure remains historical, not retroactively accepted.
Freeze fc7ebe8 as latest accepted runtime/rollback; 0ff628e remains the
previous accepted overlap/thin-border checkpoint. Preserve the 350ms
exact-seek grace, bounded 100ms frame-lag/250ms forward recovery, retry
and exhaustion handling, strict paused gate, 400ms independent boundary
hold and always-on Snap. No new measured latency, A/V offset, FPS, GPU
or pixel data; no gapless/frame-exact claim or assistant-run Qt/Windows
test. Historic 342,938 recovery and 4,064 hold policy checks unchanged.
Documentation only. No new ZIP, rebuild or repeated checklist needed.
Full OPT-2 remains open; review remaining visual, keyframe/animation/A/V
and final export/transport/cancel/validation/safe-saving criteria when
user authorizes next work. Reuse prior evidence and target gaps only.

## OPT-2.3 approved; OPT-2.3a candidate (2026-11-30)

User confirms Keyframes, Animation & A/V Consistency checked and OK;
see OPT2_KEYFRAMES_AV_ACCEPTANCE_2026-11-30.md. Qualitative report only, no new measured offsets
or detailed matrix. User approved OPT-2.3 to improve perceived Seek and
boundary responsiveness like a professional editor. See OPT2_3_INSTANT_SEEK_SEAMLESS_PLAYBACK.md.
Four stages: a immediate dispatch/bounded frame cache; b dual decoder
lookahead/preload; c continuous Timeline/audio clock; d final validation.
First candidate c8c42dd603f55c567658b37ef1a89ad2725f327b; technical note OPT2_3A_FRAME_CACHE.md.
Single clicks/final release dispatch immediately, intermediate drag
retains 45ms trailing coalescing. Exact known-PTS raw source cache,
128 MiB image bytes/240 entries, LRU, file path/size/mtime, CPU-owned
copy of existing <=960x540 committed image. Separate cached presentation
never satisfies actual decoder gate; audio/Resume still wait for real
commit. No extra GPU readback, no active prefetch or natural transition
change yet. Cold misses still incur decode/Loading; no zero-delay
guarantee. Pure C++ cache/dispatch tests PASS 150,653 optimized and
ASan/UBSan with exact verified blobs; Qt signal test added but not run,
no Windows build/latency/RAM claims. Accepted rollback remains fc7ebe8.
Delivery-only archive 92b646f2f66d479819186202a74e6a6af0290383 has eight verified runtime/build
files; do not merge delivery tree. Validate 2.3a on Windows before 2.3b.
Preserve prior accepted effects, keyframes/A/V, Snap, seek/recovery,
thin borders, render and exporter. Full OPT-2 remains open.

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

## OPT-2.3 dual decoder promotion candidate (2026-12-01)

User confirms Seek very smooth after Proxy ready on 2acfefe; residual
boundary stutter. 844-line trace: 160/160 observed Proxy hits after RAM
miss, read 3..12ms (median 4, p95 5), 158 paint-start samples median
14ms p95 22 (two delayed repeat paints, not first appearances). Both
packs reused (9358 frames / 191198194 bytes). No automatic running
cut trace or measured A/V offset; proxy Seek/scrub accepted for reported
scope only, not full runtime. User approved next work.
Candidate 5480e948c5588413f92e9af2610a7d0208ba2779; see OPT2_3_DUAL_DECODER_PROMOTION.md.
Prepare actual standby even if exact Proxy/RAM image exists; promote
only matching paused decoder with exact clock/private-sink frame evidence.
Swap active player/sink generations, preserve original callback body,
recycle outgoing decoder; MainWindow signal facade keeps ProjectController
on active player. Successful promotion keeps Media/audio sink with bounded
250ms startup grace, not an independent clock or gapless guarantee.
Unprepared falls back; bound paused prime to two attempts/350ms each
plus original deadline. Indexed Proxy bytes/format unchanged. Policy
256037 checks PASS optimized and ASan/UBSan, exact blobs verified.
Qt/Windows build, actual audio and ownership/signal behavior not tested
by assistant. Delivery bf36f926babb19917803f5125e6b0bd30200a9f1 exactly nine runtime/build files.
Do not merge delivery. Validate promoted/fallback logs, cuts, A/V,
Seek regression and Source Preview/save-load. Prior 2acfefe proxy
checkpoint retained; latest fully accepted rollback fc7ebe8.
Independent clock, import preparation/status and final checks remain.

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

## OPT-2.3c A/V clock diagnostics candidate (2026-12-01)

User authorized proceeding to the next item after accepting all three
Standby Stabilization checks. Latest accepted rollback remains 9d7c58606682754b54093022f56306b9f300ee89.
Source audit confirms Media project time maps from the active original
QMediaPlayer; gaps use elapsed time. TimelineAudio is separately mixed
48kHz stereo Int16 PCM, anchored to project position. Existing drift
correction restarts only for >350ms mismatch sustained >1000ms. Verified
promotion retains the audio sink with bounded 250ms startup grace;
fallback/explicit transport changes may suspend it. No measured residual
drift or new stutter report after acceptance, so do not replace the clock
or weaken exact-frame checks without evidence.
Candidate d63ab641056c314f8094b6cb012b70dc8e676647; see OPT2_3_AV_CLOCK_DIAGNOSTICS.md. Read-only
WFS-AV telemetry at one-second sample cadence during UI updates plus
explicit playback/cut events; run ID, elapsed and mapped positions,
actual committed frame interval, signed source-to-frame distance,
estimated audio processed clock offset, audio sink epoch/state/error,
start/stop reason and existing drift reset events. Missing data reported
as na, not zero. Qt processed time is not acoustic output latency.
No clock policy, mix, seek, promotion, proxy, renderer or export changes.
Standalone C++17 tests PASS 200022 checks optimized and ASan/UBSan;
tested blob identities verified. No Qt SDK or Windows playback in
assistant environment. Six-file delivery-only snapshot acf697b1d4590a925e495a759a15e5679a0a6b64
overlays 9d7c586; do not merge. Preserve existing Proxy. Collect 60-120s
running log after Proxy/audio preparation, including multiple adjoining
and overlap boundaries and a deliberate pause/resume/seek. Assess
software drift and sink resets against event context; no repeat of the
accepted full checklists or universal gapless claim. Independent clock
redesign only if actual evidence warrants. Automatic Proxy preparation/
status and final OPT-2.3d/OPT-2 checks remain open.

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

## OPT-2.3c acceptance (2026-12-01) — supersedes earlier pending checkpoints

User explicitly confirms: “OK, tôi thấy video/audio chuyển mượt rồi, có thể nghiệm thu”.
Accept Continuous Timeline & A/V Clock and the integrated bounded decoder
recovery stack at runtime 47f8466bce01e963e3ed8b9729582a4067692ddb for the tested scenarios.
Latest accepted rollback is now 47f8466; prior accepted OPT-2.3b
9d7c58606682754b54093022f56306b9f300ee89 remains available as an earlier checkpoint.
See OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md for the verified three-run evidence and limitations.
577 log lines; 291 clock records (247 periodic, 288 with audio sink).
All three runs reach 87712ms; elapsed 87824/87867/87851ms; 15/15 exact
promotions and 3/3 contiguous cuts, zero rejected/fallback, one audio
epoch per run, no boundary reset, no drift-reset or device error.
Six ordinary corrections succeed. At 13422ms run2, one two-step detour
verifies its outward leg in49ms but the return does not stabilize;
bounded fresh recovery succeeds (ready569ms, budget1361ms), retaining
epoch2. Do not describe this as a successful direct two-step return.
Five compensation pulses restore 1x, reduce sampled raw offset and
conservative lead, and retain their audio epochs. Maximum observed raw
offset181ms is a software-clock measurement, not speaker/display lag.
No guarantee of zero future fallback, gapless or perfect lip-sync.
Earlier accepted Seek, overlap, keyframe/animation and export evidence
retained; not newly rerun by this three-play log. No new Qt build,
benchmark or universal release qualification. Documentation only;
no runtime/test changes, new ZIP, rebuild or duplicate acceptance test.
Next scoped item: Automatic Proxy Preparation & Status (previously
user-approved, deferred until this recovery acceptance). Audit import,
project lifecycle and current proxy scheduling/status first; preserve
accepted transport, exact gates, compensation, Proxy format, renderer,
NV12 and export. Final OPT-2.3d/OPT-2 validation remains open; OPT-3 not
started. Read this acceptance before historical candidate instructions.

## Automatic Proxy Preparation & Status candidate (2026-12-01)

User authorized implementation after OPT-2.3c acceptance and asked for a
runnable test package. Accepted rollback stays 47f8466bce01e963e3ed8b9729582a4067692ddb.
Candidate runtime 95356a0c0fe329a9d0ab25bfa12b285f6ae6b423, based on docs-only 9f80c9e65baf0aede62a2364808c88d2ac168af9.
See OPT2_3_AUTOMATIC_PROXY_PREPARATION_STATUS.md. One shared Indexed Proxy store now persists across Source and
Timeline modes. Library model/selection and Timeline history changes mark
queue dirty; dedicated 250ms timer services both modes. Queue valid video
sources from library and visible Timeline references, selected/current
source priority, original cap16. Idle delay750ms; cancel cooperatively
for Play/seek/gesture/import/audio preparation/modal/export, restart work
from beginning when idle; existing single worker and storage/PTS limits
unchanged. Project replacement resets desired/ready/failure state and
cancels obsolete result; shutdown stops timer and existing worker destructor
joins. Separate Project Media label shows ready/preparing/queued/unavailable
counts and selected-video state, not a persisted media field or percent.
Idle metadata checks every2s and after accepted worker results invalidate
missing/evicted/changed packs; no rebuild loop on invalidation. Reopen
project to retry genuine failure; sources outside16-entry queue may be
queued when prioritized. Ready means last validated resident index/pack,
not proof against concurrent filesystem changes. Existing exact lookup
and original decoder fallback retained. No format change or cache reset.
Read-only audio preparation hint; mixer and playback/standby/clock logic
otherwise unchanged. Tests: pure C++17 job policy 150085 checks PASS both
optimized and ASan/UBSan, exact blobs verified. No Qt/Windows build or
runtime test here. Nine-file delivery-only ea066472a08e31510c000e295bd7e776464fe46f overlays 47f8466;
never merge. Git tree verified, not binary ZIP inspected. Candidate pending
Windows validation. Keep final OPT-2.3d/OPT-2 open.

## Automatic Proxy Preparation & Status ACCEPTANCE (2026-12-02)

User explicitly confirms: "tôi đồng ý nghiệm thu và chuyển sang OPT-2.3d — Final Validation."
Accept the eight-item Automatic Proxy Preparation & Status checklist at
0dfcfb18f33de3f8c9486b19854c01c9a17a938f for the reported Windows cases.
Latest accepted rollback is now 0dfcfb1; retain 47f8466bce01e963e3ed8b9729582a4067692ddb as
the earlier accepted continuous playback/clock checkpoint. Read
OPT2_3_AUTOMATIC_PROXY_PREPARATION_ACCEPTANCE_2026-12-02.md for detailed evidence and OPT2_3D_FINAL_VALIDATION.md for the next test scope.
The supplied 2.mp4 creation trace confirms q5 and q9 both stopped for
source-budget at 537133056 bytes vs 536870912 cap; q15 completed all
16038 source/output frames, end and source duration both 267300000us,
exitCode/status 0, validated 444307195-byte pack and ready reused=false,
buildMs=96027. One proxy hit at target0/PTS0, readMs38, requestAgeMs41.
This is measured size-triggered recovery, not proof of the precise
unlogged termination cause in the older 78e79d3 attempt.
First project-switch test appeared not to resume preparation after
Save/Open/return. User retested, including closing/reopening the app,
and reports preparation resumes. Latest trace: reused=true for 313
frames/9537232B/16ms, 9873/303379018B/29ms, 8507/184127785B/26ms;
new 8768-frame q5 pack 253026174B, exit0, lastEndUs292558934 vs
duration292558933, ready reused=false buildMs28166. No direct switch
or cancel chronology in that excerpt; lifecycle retest accepted by
user report plus reuse/new-build evidence. First intermittent symptom
not reproduced or root-caused; no code fix claimed. Rebuild from start,
not resume partial encoding. Seek/scrub and foreground requeue passed
by user report. Preserve prior evidence and scope; no universal media,
gapless, resource or visual parity guarantee. No new assistant-run
Qt/Windows test. Documentation only; no runtime/test code changes,
new ZIP, rebuild or proxy deletion. OPT-2.3d Final Validation begins
on accepted 0dfcfb1. Full OPT-2 exit criteria remain open; OPT-3 not started.

## OPT-2.3d D3 gap-aware candidate (2026-12-02)

User reports D1/D2/D4/D5/D6 PASS at accepted 0dfcfb1; D3 not accepted.
New observed Video -> Gap -> Video transition stalls, and user reports
stutter can remain after subsequently moving previously separated clips
into adjoining/overlap layout. Clips initially adjoining/overlapping
work well. User directs scope to genuine gaps, not a general retune.
Actual run19 starts at59365, cut60022 at elapsed716, gap-enter at765
with audio epoch41->42, gap length683 to60705, gap cut elapsed1424.
Boundary image target38109/PTS38104733 paint-start10ms; actual decoder
commit wait416ms, media-ready at1880 (456ms after gap cut), audio
epoch42->43. Correct AV1 incoming frame [38104733,38138100) at38109.
Pause at61601 elapsed2764. This excerpt establishes real gap fallback
and audio resets, not the cause of later edited adjoining/overlap
stutter or actual acoustic/display latency. No preload of the next
decoder across the gap in the old phase-specific scheduler.
Candidate d1e8163577b8be8acd895c2cd413196ba757cfe3, overlay four runtime/build files on 0dfcfb18f33de3f8c9486b19854c01c9a17a938f,
delivery cd893b01c676e3ace166c6862d3a7000df23005a; see OPT2_3D_GAP_AWARE_PROMOTION.md. Look through a genuine gap (clipId0,
empty path) only; same 3s lookahead to incoming video, existing media
or elapsed gap clock for recovery budget. Natural stable-plan Media
-> Gap avoids suspend and retains only matching standby request.
Gap -> Media can promote through unchanged exact decoder gate; otherwise
existing bounded fallback. No changes to cache, audio engine, decoder
stabilization, compensation policy or exporter. Existing directly
adjoining/overlap transition paths retained. Added gap-target,
gap-enter-continuous and fromGap trace fields. Pure C++ policy tests
200023 PASS optimized and ASan/UBSan, stand-in half-open Plan/Segment
types; exact tested header/test hashes verified. No Qt/Windows build.
Retest D3: short/long gap, playback begun inside gap, then edit same
gap closed and overlap, verify previous direct-cut behavior. Preserve
all five reported PASS items; target affected regressions only.
Latest accepted rollback remains 0dfcfb1; candidate not accepted.
Final OPT-2.3d and full OPT-2 remain open.

## Final Validation acceptance / remaining Lines scope (2026-12-02)

OPT-2.3d and integrated OPT-2.3 accepted at d1e8163577b8be8acd895c2cd413196ba757cfe3 by user confirmation, including five successful gap/direct retests (5/5 promotions, no fallback, audio epochs17..21 each continuous). See OPT2_3D_FINAL_VALIDATION_ACCEPTANCE_2026-12-02.md. P1-P6 Preview/Export Consistency user reports PASS but explicitly reserves Waveform Lines design and requests root Waveform Lines Doc.md bump algorithm. All other accepted results preserved; final OPT-2 closure and OPT-3 pending this scoped Lines change. Latest accepted rollback d1e8163. No new encoder metrics claimed. Root specification preserved unchanged (blob bdb0ca97fd6137918d55ec37f75ece69cbf10de0). See OPT2_WAVEFORM_LINES_BUMP.md.

## Waveform Lines Bump implementation candidate — 2026-12-02

Runtime e674dbb1a02bb0bc74d24ddcab5af2ec17420b95; overlay only the 17 runtime/build files from https://github.com/Huytrhg/WaveformStudio/archive/0f829e435d5ad1a9f20119af5cc9b2dc904ebd48.zip onto accepted d1e8163. Delivery branch is archive-only, never merge. Back up the project before saving new Lines properties. Run CMake, Clean Project, Rebuild Project (Release); keep valid proxy caches. Read OPT2_WAVEFORM_LINES_BUMP.md for mapping, deliberate adaptations, limitations, test scope and targeted Windows checklist. Standalone policy/audio tests pass 275595 assertions each in optimized and ASan/UBSan builds. Qt integration tests added but not executed here; actual Windows build, appearance and playback/export performance pending. OPT-2.3 remains accepted; full OPT-2 closure awaits Lines visual acceptance; OPT-3 not started.

## Lines performance/Gradient follow-up (2026-12-02)

User confirms L1-L4/L6 PASS at e674dbb; L5 fails due to stutter and requests additional Gradient like Bars. New candidate d9a6b38c71df84d5622f7ecbdade83a992bc4e84, nine-file overlay https://github.com/Huytrhg/WaveformStudio/archive/d2050ef62879d19642b6dd4f5c47f27edc1f6246.zip on e674dbb, archive-only branch never merge. See OPT2_WAVEFORM_LINES_FAST_GLOW_GRADIENT.md. Alpha16 rolling Gaussian approximation, mirrored halo reuse and grow-only ROI scratch; optional Lines Color Mode Two Colors/Gradient shares existing palette. Bump geometry, FFT/level, transport/proxy and Filled blur blobs unchanged. 303411 standalone optimized and ASan/UBSan checks each; no Qt/Windows build or actual FPS measurement. Retest L5 and Gradient/halo, save/reopen and smoke-test other modes. Full OPT-2 open; OPT-3 not started. Accepted rollback d1e8163, partially accepted Lines geometry checkpoint e674dbb.

## Lines audio-reactive and lightweight sampling candidate (2026-12-02)

User reports d9a6b38 L5c/d/e PASS, L5a/b still stutter despite improvement, and bumps during near silence. Reference formula retains 0.35 floor at L=0. Candidate d43190b8389e768dd99eed1d5662ede487f7cfb0 deliberately replaces runtime Lines-only FFT level/history with 20ms stereo RMS activity, smooth -50..-12dBFS knee, finite interpolated release, zero-floor gain. Keep reference helpers and document unchanged, same bump shape/phase, Fast Glow/Gradient, transport and other modes. Skip unused legacy Lines envelope; keep shared raw bands. Lines Neon/speed displayed in x units and Preview-header Diagnostics adds audio/paint timings. 577843 pure C++ checks PASS each optimized and ASan/UBSan; Qt/Windows and real FPS pending. Overlay eleven-file delivery https://github.com/Huytrhg/WaveformStudio/archive/12ab967eb6258bb06a5f0a9274c1082c1206122b.zip on d9a6b38; never merge delivery-only tree. See OPT2_WAVEFORM_LINES_AUDIO_REACTIVE.md. Retest silence/music response, 1x/3x/5x neon, matching short export and diagnostics if stutter. OPT-2 remains open; accepted rollback d1e8163.

## OPT-2 final acceptance and workspace polish (2026-12-02)

User confirms R1-R5 PASS on d43190b8389e768dd99eed1d5662ede487f7cfb0: silence, quiet/loud response, smooth 1x/3x/5x neon, QSV parity. Together with previous D1-D6, P1-P6 and Lines results, closes agreed OPT-2 scope. See OPT2_FINAL_ACCEPTANCE_2026-12-02.md. Accepted rollback now d43190b. User requests five separate usability improvements. Candidate 85ef2c5ab48565e03b54e99e765daa3fe5f0609f adds Lines swatches, trim cursor, S pointer-cut mode with 1px dashed guide and existing linked split/Undo rules, borderless Audio waveform, double-click multi-media Import with serial queue and lifecycle guards. Ten-file overlay https://github.com/Huytrhg/WaveformStudio/archive/77f7510217844662d37209fc84e9a0c5287d8263.zip on d43190b, delivery-only tree never merge. 103786 pure C++ queue checks PASS each optimized and ASan/UBSan; new Qt cut-mode test not executed. No Qt/Windows build, physical cursor/swatch inspection or real batch decoder validation here. Accepted renderer/audio/export blobs unchanged; proxy scheduler only gains full-batch busy check. See WORKSPACE_INTERACTION_POLISH.md. Await targeted U1-U5 retest before accepting workspace candidate. OPT-3 remains planned, not started.
