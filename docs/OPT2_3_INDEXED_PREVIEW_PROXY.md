# OPT-2.3 - Indexed Preview Proxy and persistent standby decoder

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Base: ce66c06d466c86d3838cb67af3017c4522a773b8
Previous candidate: 032ada68c35c8af4e1b0e2908fdefac77d88c82e
Latest accepted rollback: fc7ebe863180fb0f2db87015a3598084a8870456
Candidate runtime: 2acfefe63a79ccf211d71069c15bc81c186d131c
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/e25a41afd8c6b764dd140599b625626f25541779.zip
Status: Seek/scrub after ready confirmed very smooth by user on 2026-11-30;
residual boundary stutter. Prior tested proxy checkpoint, not full runtime
acceptance. Follow-up actual decoder promotion candidate 5480e94; see
OPT2_3_DUAL_DECODER_PROMOTION.md.

User reported only slight improvement after active frame preloading, then
approved the proposed Preview Proxy Media & Persistent Dual Decoder direction.
This is the first implementation step: indexed independently compressed
Preview images and warm reuse of the existing isolated standby decoder,
NOT true dual-decoder promotion or continuous project/audio clock.

## Previous Windows trace (032ada6)

Recounted the supplied log locally:
- 63 RAM-cache lookups (including repeated dispatch lookups): 12 hits,
  51 misses (19.05% hit rate). 64 images, 132,710,400 bytes (126.5625 MiB).
  At 30fps, 64 consecutive images cover about 2.13s, not the whole project.
- 10 cache-paint-start samples: 11..67ms, median 19.5ms. This is time to
  start painting, not completed presentation latency.
- 54 coalesced requests, 13 WFS-PRELOAD start lines, 8 ready lines.
  Ready ages: 267, 210, 129, 178, 125, 57, 46, 43ms; median 127ms.
  No inference that all unmatched starts failed; some were superseded.
- One final primary image-ready requestAgeMs=105. Log has no running=true
  or boundary-image-used evidence; no measurement of automatic cuts.
- Repeated opening of the same AV1 1080p30 source while scrubbing matches
  the code path where beginAt calls cancelPreload and destroys the standby
  decoder. Original 45ms debounce still allowed repeated primary seeks
  while the user was moving. No acceptance of either 2.3a or 032ada6.
  Avoid comparing hit rate directly to prior different workload.
  Do not publish local paths or media names from the user's log.

## Design and runtime changes

1. timelineproxypolicy.h and timelineproxystore.cpp/.h: disk-backed indexed
   JPEG image pack. Unlike a long-GOP proxy video, each image is independently
   readable and decodable; use a binary timestamp search and direct byte read.
   640x360 bounding size, preserve aspect ratio (even dimensions), no upscaling,
   MJPEG quality setting 5, 8-bit SDR 4:2:0 with explicit output range/matrix.
   JPEG/resampling are lossy; visual parity with original/Qt color handling
   is not pixel-exact. A temporary lower-resolution image can be visible
   before the original image arrives. This is a presentation-only proxy;
   ordinary playing media, actual decoder gate, audio and Export still use
   the original source and original timeline mapping.
2. Inspect original with ffprobe JSON. Initially accept a single video
   stream with known zero-based format and stream start, known duration
   (<=3600s), square pixels, supported 8-bit SDR formats, no attached picture,
   rotation/display matrix or interlacing; reject unsupported or ambiguous
   metadata. Use FFmpeg -copyts, -noautorotate, -fps_mode passthrough,
   scale/setsar/settb=1/1000000/showinfo in the SAME encode that writes raw
   MJPEG. Require explicit frame PTS, duration and sequential frame index.
   ffprobe raw MJPEG packet size,pos provides exact byte positions, not
   estimated frame offsets. Validate matching counts, increasing PTS,
   contiguous packet bytes, JPEG markers and total source duration (2ms
   rounding allowance). Half-open intervals use actual duration clipped
   to next start; gaps are misses. Never infer missing timestamps or use
   a nearby frame as if exact. Unsupported FFmpeg showinfo versions without
   frame duration fall back. FFmpeg executable resolution: existing
   C:/ffmpeg/bin/ffmpeg.exe and ffprobe.exe, else PATH. Qt JPEG plugin required
   for direct image reading. No new linked SDK dependency.
3. Generate/load one job at a time via QtConcurrent and QProcess in worker,
   start when Timeline is active and idle/paused (including gaps/end),
   prioritize current and visible planned sources; max 16 resident sources.
   No blocking generation on the GUI. One decoder/encoder/filter thread per
   FFmpeg job, bounded metadata/line/frame counts and process deadlines
   (30s inspect, 10min encode, 2min packet probe). An already-started build
   can continue when the user plays, so observe CPU/disk contention. No
   start while Export; asynchronous cancellation on Export/leave/project
   source removal; cancellation may need a short process shutdown interval.
   App destruction cancels and waits for outstanding worker.
4. Store in QStandardPaths::CacheLocation/wfs-indexed-proxy-v1; key is
   SHA-256 of revision and original path/size/mtime, not content hash.
   Recheck original metadata before publication and on request via existing
   cache key. Does not detect external edits preserving path,size,mtime.
   Versioned directory contains frames.mjpg and fixed binary index.bin.
   Build in temporary directory, validate, QSaveFile index, rename complete
   directory to publish. Reopen validated index, reuse across sessions.
   Worker takes a cache build lock; concurrent process contention falls
   back. Evict older versioned cache entries by index modification time
   when reserving space, not user media. 512MiB per source image pack,
   2GiB total app proxy pack/index budget, max 120000 frames, <=2MiB per
   JPEG, at most 16 resident source indexes; reserve full per-source
   allowance and 64MiB free disk margin. Index overhead up to ~3.7MiB per
   source. Partial or oversized jobs discarded, no partial proxy published.
   Temporary overshoot from FFmpeg output limit may be up to a packet before
   termination; quota applies to published pack/index, not all system
   files. Cache unavailable/evicted/corrupt => truthful original path.
   Do not claim total app RAM <=128MiB; index, decoder, current image and
   temporary image allocations are separate.
5. RAM exact hit remains first priority; on miss, directly open proxy pack,
   read only indexed JPEG (<=2MiB), check SOI/EOI, decode with QImageReader
   and check dimensions <=640x360. Bounded synchronous read/decode on GUI
   for immediate presentation; slow disk/antivirus may cause latency.
   setTimelineSeekImage remains separate from videoImage and committed
   decoder metadata. Compose actual timeline effects at requested time.
   If an exact image is ready, extend only intermediate scrub idle delay
   to 180ms to avoid redundant primary seeks; click/release dispatch
   immediately. Miss keeps 45ms and existing preloader/decoder fallback.
   Existing gate, retries, pause/resume, source clock and audio suspension
   unchanged. No unconditional unlock or incorrect source substitution.
6. Exact next visible boundary image can be read from proxy and pinned in
   3s lookahead or looked up at cut. Existing incoming image bridge capped
   at 400ms; main decoder still changes source/seeks and can pause audio.
   Contiguous same-file cut fast path retained. No claim of gapless cuts.
7. Standby cancel distinguishes cancel-job/keep-decoder from full release.
   Reuse loaded decoder/sink only for same source identity and non-invalid
   backend; exact source/PTS rules remain. Release on actual source change,
   invalid media, effective plan change, gap/end, leave, export or after
   15s idle since last use/cancel. No third decoder or new raw frame routing.
   Add WFS-PRELOAD cancelled and start reused=true/false, idle-release.
   Add WFS-PROXY prepare/ready/unavailable (hashed short source ID, reuse,
   frames, bytes, elapsed buildMs or reason), hit (readMs, timestamp,
   requestAgeMs), boundary-ready and read-failed. No local source paths in
   these new diagnostics. Existing cache-paint-start measures paint start.

## Verification

Exact tested pure C++ source blobs:
- timelineproxypolicy.h e06af4ed2b21919a22c1fb7f5a06fff50fafebb3
- tests/previewseek/test_proxy_policy.cpp bc45aa4740d7ea5347fa83a1bfb1fb0583a9396e
g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic: PASS 500,523 checks.
g++ -std=c++17 -O1 -g -Wall -Wextra -Werror -pedantic
-fsanitize=address,undefined -fno-omit-frame-pointer: PASS 500,523 checks.
Randomized timestamp/index reference comparisons, malformed data, packet
bounds, gaps, overflow, truncated output, nonzero/duplicate PTS and
sequence reset. Exact tested blobs verified against runtime tree.

Actual Linux FFmpeg 7.1.5 runs with the production scale/PTS/MJPEG/packet
index arguments against synthetic MP4 fixtures. The optional test arguments
are encode.log, packet.csv, raw.mjpg, source stream duration in microseconds.
Tests verified each JPEG packet's start/end markers and contiguous offsets,
count and timeline intervals; all passed:
- H.264 29.97fps: 36 frames, 273116 bytes (500633 checks).
- H.264 60fps: 72 frames, 548064 bytes (500741 checks).
- AV1 30fps: 36 frames, 273781 bytes (500633 checks).
- VFR H.264: 29 frames, 220505 bytes (500612 checks).
- Full HD H.264 60fps BT.709, downscaled to 640x360: 90 frames, 1331175
  bytes (500795 checks optimized and ASan/UBSan).
Synthetic HD fixture: 1000 warm local open/read/JPEG decodes with Pillow
(not Qt), median 0.660ms, p95 0.864ms, max 12.196ms, all 640x360.
Not Windows, not cold SSD latency, not full GUI paint time or measured
speedup against user's media; don't extrapolate. Actual fixture command
pattern: ffmpeg -hide_banner -nostdin -nostats -y -loglevel info -xerror
-threads 1 -filter_threads 1 -copyts -noautorotate -i INPUT -map 0:v:0
-an -sn -dn -vf "scale=w='min(640,iw)':h='min(360,ih)':force_original_aspect_ratio=decrease:force_divisible_by=2:out_color_matrix=bt601:out_range=full,setsar=1,settb=1/1000000,showinfo"
-fps_mode passthrough -c:v mjpeg -threads 1 -q:v 5 -pix_fmt yuvj420p
-fs 536870913 -f mjpeg PACK; ffprobe -v error -f mjpeg -show_packets
-show_entries packet=pos,size -of csv=p=0 PACK.

Qt SDK not installed in assistant environment. Qt worker, disk publication,
cache reuse/eviction, JPEG plugin, preloader reuse and app integration
reviewed in source but not compiled or run on Windows. Existing gate,
renderer, project schema, NV12, audio engine, exporter and media paths
untouched. Eight runtime/build files: CMakeLists.txt,
timelineplayback.cpp/.h, timelinepreloader.cpp/.h, timelineproxypolicy.h,
timelineproxystore.cpp/.h. Test file and CMake test target remain GitHub.
Delivery-only archive verified exact eight Git tree/blob identities;
GitHub-generated binary ZIP not downloaded in assistant environment.

## Windows validation

1. Overlay eight files on 032ada6. Close running app, Clean/Rebuild Release.
   Open same project and enable Timeline Preview, pause. Let background
   preparation finish (WFS-PROXY prepare then ready per visible source).
   If unavailable, send reason and ffmpeg -version; do not treat original
   fallback speed as proxy result. Initial generation may take time.
2. After ready, click random positions in both sources, including positions
   not previously played. Observe correct frame/no Loading on supported
   proxy hit. Send WFS-PROXY hit/readMs and cache-paint-start samples.
   RAM hit does not emit proxy hit. Actual commit may still arrive later.
3. Drag rapidly through same/other source and release, check correct scene,
   final frame and Resume; check preloader start reused=true and cancelled.
   Compare perceived response and logs, not arbitrary zero-latency promise.
4. Close/reopen project/app; expect WFS-PROXY ready reused=true for unchanged
   cached media. Test gap/end, plan edits, unsupported media fallback,
   Hybrid GPU/CPU fallback, accepted effects/Keyframes and obvious A/V.
5. Play through overlapping/adjoining clips from before the cut. Look for
   boundary-ready and boundary-image-used, correct incoming image. Report
   remaining freeze, Loading or audio break; true decoder promotion is not
   implemented yet. Check no playback/RAM or disk contention regression.
6. Test a short Export or smoke-check if convenient; original source stays
   unchanged and proxy job cancellation should be observed if active.
   No repeat unrelated Glow or prior benchmarks required.

Do not mark 2.3a/b or OPT-2 accepted yet. After validating indexed preview,
the next scoped step is actual standby decoder promotion with independent
source/sink identity and correct original-source save/load behavior, then
continuous project/audio clock and final validation. No unconditional
gapless claim. Latest accepted rollback remains fc7ebe8.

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
