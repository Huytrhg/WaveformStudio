# OPT-2.3 - Instant Seek & Seamless Timeline Playback

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted baseline: fc7ebe863180fb0f2db87015a3598084a8870456
Scope approved by user: "Đồng ý triển khai OPT-2.3".
Keyframes/Animation/A/V user acceptance: OPT2_KEYFRAMES_AV_ACCEPTANCE_2026-11-30.md.

## Goal and constraints

User requests correct image immediately at a clicked Timeline time, smooth
scrubbing and seamless transitions across overlapping/adjoining clips,
without normal Loading/Seeking flashes. Aim for the perceived responsiveness
of a professional editor; do not claim every arbitrary cold compressed-video
seek has zero latency. GOP structure, decoder/backend, storage, preview
compositing and audio clocks impose real limits. Missing/invalid media and
long waits must retain meaningful status/error handling. Do not fake
responsiveness with a wrong or out-of-time frame or unbounded retries.

Current baseline uses a single QMediaPlayer, 45ms trailing Seek debounce,
source stop/open/seek on natural transitions, committed-image gate and
bounded running recovery. Audio suspends during Waiting. Boundary hold
(max 400ms) masks a short black flash but is not prefetch or gapless.
WfsVideoPlan already selects topmost visible clip and exact source offset
using half-open intervals. Preview images already downscale to 960x540.
Retain Source Preview, accepted Effects/Spectrum/NV12/native renderer,
export transport and project schema. Keep the existing paused Seek gate,
running recovery and rollback boundary until replacement is independently
validated. Do not conflate cache presentation with decoder readiness.

## Staged implementation

| Stage | Scope | Status |
|---|---|---|
| OPT-2.3a | Immediate click/release dispatch; bounded exact source image cache; newest drag request wins; measure latency | 2acfefe indexed Proxy Seek/scrub very smooth after ready, confirmed by user; prior c8c42dd and 032ada6 insufficient |
| OPT-2.3b | Lookahead from visible VideoPlan; separate standby decoder/source and verified prepared frame(s); atomic promotion at adjoining/overlap boundaries | ACCEPTED at 9d7c586 on 2026-12-01; all three targeted retests passed, including large overlap |
| OPT-2.3c | Continuous project/audio clock across prepared transitions, bounded buffering/recovery; avoid unnecessary audio reset; keep seek/animation state consistent | ACCEPTED at 47f8466 on 2026-12-01: 15/15 promotions, 18/18 interior cuts, zero fallback or boundary audio reset; five effective compensation pulses, user confirms smooth transitions. Outward detour verified, return timed out, fresh recovery succeeded. No independent-clock redesign. |
| Follow-on | Automatic Proxy Preparation & Status: import/project lifecycle, bounded background preparation and visible readiness | ACCEPTED at 0dfcfb1 on 2026-12-02 (8/8); latest rollback; see OPT2_3_AUTOMATIC_PROXY_PREPARATION_ACCEPTANCE_2026-12-02.md |
| OPT-2.3d | Cold/warm random Seek, rapid scrub, prepared and unprepared boundaries, A/V, RAM and rendering regressions; final OPT-2 exit criteria | ACCEPTED at d1e8163; see OPT2_3D_FINAL_VALIDATION_ACCEPTANCE_2026-12-02.md |

2.3a is deliberately passive caching of already committed Preview frames,
not an independent FFmpeg decoder or active neighborhood prefetch. The
existing Qt asynchronous decoder handles misses. Active lookahead/prefetch
belongs to 2.3b, with resource caps and independent source/generation
identity. If decoder readiness is inadequate for continuous audio, use a
correct bounded fallback rather than pretending the frame was ready.
The user reported insufficient improvement in both early candidates and
approved indexed Preview Proxy Media & Persistent Dual Decoder. First
proxy/standby runtime 2acfefe uses independently compressed indexed JPEG
images on disk for exact seek presentation, not actual proxy playback or
promotion. See OPT2_3_INDEXED_PREVIEW_PROXY.md. No new linked SDK dependency.

## Proposed measurements and acceptance

- Cache hit: aim to schedule correct source image within one Preview/display
  cycle (roughly 16-33ms under suitable load). Measure request-to-paint-start
  and actual paint/presentation separately. No measured Windows baseline or
  new result yet.
- Cache miss: immediate request dispatch, then backend latency as measured;
  correctness and no persistent Loading. Rapid scrubs prioritize final time.
- Prepared transitions: aim to switch at the scheduled boundary within
  one frame; no visible Loading/Seeking or obvious audio break. Unprepared,
  invalid media and slow storage require truthful bounded fallback.
- Cache RAM bounded; avoid additional GPU readbacks/decoder-buffer retention.
  Verify steady playback and release on project/source changes.
- Verify trimmed/same-source clips, different files, upper/lower reveals,
  gaps/end, repeated seek to 0/boundaries, track visibility/edits, rapid
  request cancellation, existing effects, CPU fallback/Hybrid GPU and A/V.
  Reuse prior accepted evidence; test affected regressions only.

No absolute zero-delay, universal frame-accurate or gapless claim. Full
OPT-2 still requires remaining visual checks as warranted and end-to-end
CPU medium/veryfast/QSV, bounded transport, Cancel, validation and safe
saving criteria. OPT-3 stays planned after OPT-2 acceptance.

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

## Proxy SAR Compatibility candidate (2026-12-02)

User retested Automatic Proxy Preparation 95356a0: some imported videos
reach Ready, others Unavailable: unsupported-timing-or-format. Automatic
scheduling/status preliminarily works; not fully accepted. User provided
ffprobe JSON for three rejected H.264 progressive yuv420p MP4 sources:
1264x720 24fps/313 frames/13.041667s, 1920x1080 60fps/16038
frames/267.3s, and 1280x720 24fps/192 frames/8s. All stream and
container starts zero, known duration, no sample_aspect_ratio field.
All pass the other inspected metadata gates. Original inspect required
exact string "1:1" and rejected absent SAR before encoding. User
authorized scoped compatibility fix. See OPT2_3_PROXY_SAR_COMPATIBILITY.md.
Runtime 78e79d385e373f0d84893e85b193c9da813189c0 overlays 95356a0 (three runtime/build files).
Explicit 1:1 chain unchanged. Missing/empty/N/A/0:1 metadata qualifies
only with sequential named pre-scale showinfo evidence of SAR0/1 or
1/1 and progressive frames, matching nonempty output count; otherwise
reject before publishing. Pixel-square assumption only for unspecified
SAR. No second full decode. Existing output PTS/index/pack validation,
cache format/identity, limits, idle scheduling, transport and audio
unchanged. FFmpeg7.1.5 synthetic one-second fixtures with matching
resolution/fps produced 24/60/24 indexed frames; non-square4:3
rejected; explicit square old/new filter test packs byte-identical.
Pure C++17 SAR policy PASS100031 both optimized and ASan/UBSan; real
fixture mode PASS100034; exact tested helper/test and unchanged index
header blobs verified. No original source media or Qt/Windows build
tested. Long 16038-frame source can still exceed 512MiB pack cap or
other existing eligibility checks. Delivery dd69feee331e7d4ebbef338821e38b60b079ae8e verified
three-file tree/blobs, not binary ZIP. Retest actual three videos and
remaining auto-preparation checklist before acceptance. Accepted
rollback remains 47f8466bce01e963e3ed8b9729582a4067692ddb; final OPT-2.3d / OPT-2 still open.

## Proxy Budget Diagnostics & Adaptive Quality candidate (2026-12-02)

User confirmed two of three previously rejected missing-SAR MP4s now
create proxies at 78e79d3. Remaining source 21400e0b reports
sar-unspecified then encode-failed-or-unsupported-pts at age23766ms.
Context suggests 2.mp4 (1920x1080,60fps,16038 frames,267.3s); actual
cause not established by that generic message. User also confirms same
message in UI and approved scoped diagnostics/adaptive-quality fix.
See OPT2_3_PROXY_BUDGET_ADAPTIVE_QUALITY.md. Runtime 0dfcfb18f33de3f8c9486b19854c01c9a17a938f, overlay three files on 78e79d3,
delivery 420bdb9b4db39e883f6b0836f2e4af6059f6b985. Existing valid proxies remain reusable.
Measure pack bytes and distinguish process/timeout/parser/size failure.
Only verified size stop or clean over-cap exit permits q5->q9->q15,
one staged pack, same source identity, shared 600000ms encode budget.
No retries on rejected PTS/SAR evidence, cancellation, timeout or
unrelated process error. No FPS/geometry/index/cache format changes.
Retain 512MiB published pack, 2GiB disk cap and existing foreground
cancellation; staging may briefly overshoot before polling/FFmpeg stop.
FFmpeg7.1.5 synthetic one-second 60fps fixture: artificial650000-byte
cap produced q5 789644B/56 JPEG packets despite60 output stamps and
exit0, q9 612996B/60 packets valid; artificial500000-byte cap q5
524443B/37 packets, q9 533372B/52 packets, q15 470087B/60 valid.
q9/q15 successful output stamps equal original q5 fixture; real JPEG
markers/exact index verified. Pure C++17 helper PASS100152 optimized
and ASan/UBSan; exact tested hashes verified. Not original long video,
no Qt/Windows build. Candidate pending user retest; accepted rollback
47f8466. Automatic preparation and final OPT-2.3d/OPT-2 remain open.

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
