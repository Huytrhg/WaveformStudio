# OPT-2.3 — Automatic Proxy Preparation & Status

Date: 2026-12-01 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted rollback: 47f8466bce01e963e3ed8b9729582a4067692ddb
Base docs HEAD: 9f80c9e65baf0aede62a2364808c88d2ac168af9
Unpublished initial draft: e519ba7e3ab4589db553d7e720e0464ad4e89add
Candidate runtime: 95356a0c0fe329a9d0ab25bfa12b285f6ae6b423
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/ea066472a08e31510c000e295bd7e776464fe46f.zip
Status: accepted at follow-up runtime 0dfcfb1 on 2026-12-02, see OPT2_3_AUTOMATIC_PROXY_PREPARATION_ACCEPTANCE_2026-12-02.md. Original candidate history below.

## Scope and source audit

User approved Automatic Proxy Preparation & Status following acceptance of
OPT-2.3c at 47f8466. The previous Proxy Store belonged to TimelinePlayback,
queued visible VideoPlan sources at activation/refresh and was serviced
only by the 20ms Timeline tick. It reset on Timeline entry/leave.
Imported videos are already validated by MainWindow's asynchronous
metadata probe before insertion into Project Media (UserRole path,
UserRole+1 duration, +2 kind, +3 hasAudio). ProjectController restores
the same data after validating/relinking the document. Snapshot reads
item text as media name, so do not append status to that text or mutate
persistent media roles.

Keep the accepted indexed JPEG v1 format, identity (path,size,mtime),
exact known half-open PTS lookup, FFmpeg settings, one worker, 640x360
maximum, 512MiB/source, 2GiB total, 16 resident/desired sources, 120000
frames/source, original eligibility and cancellation limits. No changes
to preloader, strict promotion, clock compensation, export algorithms,
project schema, GPU/NV12, Spectrum renderer, or audio mixing. Proxy
continues to be preview-only still-image assistance; real decoder is
responsible for actual playback and exact frame commitment.

## Implementation

- TimelinePlayback owns the existing single TimelineProxyStore throughout
  Source and Timeline modes; entering/leaving no longer resets it.
  Project Media model rowsInserted/rowsRemoved/modelReset/dataChanged,
  selection and Timeline history mark source list dirty. New 250ms timer
  services regardless of Preview mode, instead of old 20ms tick poll.
  Coalesce changes and refresh the source list while idle, or at existing
  Timeline activation/plan refresh. Valid Video entries only; include
  visible Timeline references. Current Timeline source and plan precede
  library in Timeline mode; selected video first in Source mode, then
  library, then visible plan if space. Deduplicate path and use current
  original file metadata. Keep existing request-time prioritization.
  Only up to16 valid sources are managed, not an unbounded queue of every
  project video. Selected media outside the working set reports Not queued.
- Wait >=750ms of observed idle before starting worker. Block/cancel on
  running transport, PlayingState, pending Timeline seek/Waiting, slider
  drag, active Timeline gesture, pending video/audio import, TimelineAudio
  cache preparation, active source analyzer/direct QProcess, active modal
  widget, and Timeline export. Legacy source export marks its process
  throughout setup and encoding; explicit cancel requests at both export
  entries, Play, import. Source mode playback signal also cancels.
  Cancellation is cooperative; worker stop may take time and no strict
  CPU isolation/instant stop guarantee. Completed but cancelled result
  is not adopted in RAM; any fully atomically published disk cache may
  be reused later. Cancelled requests become eligible again; encoding is
  restarted, not resumed mid-stream. Long/frequent foreground actions
  may delay readiness indefinitely. Existing worker implementation,
  timeout, atomic staging and disk budget unchanged.
- Project replacement calls resetProxyPreparation after leave and before
  applying new document; cancels old worker and clears desired, ready,
  attempted, failure and selected UI identity. Only one worker until
  old future finishes. Obsolete/cancelled result discarded. Old valid
  on-disk cache not deleted. Destructor stops timer/resets store before
  other MainWindow teardown; existing store destructor cancels and
  waits for worker. No new persistent project fields.
- Separate wrapping plain-text QLabel projectProxyStatus in Project Media:
  counts ready/preparing/queued/unavailable, selected source status,
  idle-only preparation and pending queue refresh notices. Ready,
  Preparing, Queued, Cancelling; queued again, Unavailable with reason,
  Source missing or invalid, Not queued (resident limit). Cancelling
  counted as queued in aggregate. No fabricated percentage, no file
  name/role changes. Existing statusBar remains available to import/audio
  etc rather than overwritten with proxy notices. Counts describe the
  managed set, not every library item. Selected identity reflects last
  queue refresh (while busy update deferred).
- Retain worker failures per desired identity. On idle every2s and when
  adopting a worker result, check previously ready original identity,
  regular non-symlink pack/index presence and expected lengths. Remove
  invalidated ready result and mark cache-evicted-or-source-changed;
  existing lookup failure additionally marks cache-read-failed.
  Do not automatically regenerate evicted packs in a loop when working
  set exceeds disk budget. Genuine failure can be retried by reopening
  project (also new identity/requeue after removal). A valid cached index
  can be reused with reused=true. Ready is last-validated state; no
  continuous checks during playback, no full re-read/hash at each timer,
  no guarantee against external simultaneous eviction, same-size
  corruption, or source changes preserving size/mtime. Existing lookup
  validates image and falls back on failure. Source metadata checks and
  library enumeration run on GUI thread only at queue/idle checks; measure
  responsiveness on real storage. Cache limits/format unchanged.
- WFS-PROXY prepare/ready/reused/unavailable/hit/read-failed retained.
  Add cancel-request, cancelled, invalidated with short sourceId.
  No new path logging. The helper WfsProxyJobs supplies tested state
  precedence, idle gate, result publication gate and resident metadata
  size checks. Audio header only adds read-only preparingCache() hint.

## Verification and delivery

Pure C++17 helper/tests locally executed:
timelineproxyjobpolicy.h 23d7b2b972eb98dd6ab72bc47395852afea105eb
tests/previewseek/test_proxy_job_policy.cpp 8a11a02a3e3113609c6af488c2988e5bfb7d2aae
g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic: PASS 150085 checks.
g++ -std=c++17 -O1 -g -Wall -Wextra -Werror -pedantic
-fsanitize=address,undefined -fno-omit-frame-pointer -no-pie:
PASS 150085 checks. State matrix, idle threshold, canceled/obsolete
result rejection, pack/index metadata presence/length/overflow and
randomized invariants. These do not exercise Qt signals, actual worker
scheduling, file I/O or Windows integration. No Qt SDK/Windows build
available here. Source diff reviewed and CMake-listed files verified.
Exact helper/test blobs match the executed files.

Nine overlay runtime/build files: CMakeLists.txt, mainwindow.cpp,
projectcontroller.cpp, timelineaudio.h, timelineplayback.cpp/.h,
timelineproxyjobpolicy.h, timelineproxystore.cpp/.h.
Verified exact delivery tree/blob identities against runtime.
Development test source and test CMake stay on GitHub. GitHub-generated
ZIP not downloaded/verified as binary here; delivery-only commit must
not be merged. Preserve 47f8466 accepted rollback.

## Windows retest (Release)

Close app, overlay all nine files on 47f8466, Run CMake, Clean/Rebuild
Release. Preserve cache and use a short new supported video not
previously cached to verify actual cold preparation.
1. New project, import that video, do not drop on Timeline. After
   inspection and idle, observe Preparing then Ready, WFS-PROXY prepare
   and ready reused=false. Import a second video, confirm serial
   processing and selected/aggregate states. No need to erase existing
   cached media.
2. Drag ready video onto Timeline, Seek/scrub and Play. Verify no need
   to rebuild existing proxy on mode change, WFS-PROXY hit when applicable,
   smooth playback/audio. Try Play during preparation on a fresh long
   enough source; expect cancel-request/cancelled and no new prepare
   until idle; pause and see preparation restart/reuse. A fast completion
   may mean there is nothing left to cancel, so do not require a pulse.
3. Save/reopen project, observe ready reused=true for valid cached video
   after idle. Remove unused video or open New Project while a job runs;
   old result must not populate new project's label. Audio-only import
   must not queue video proxy. Check missing/unsupported source status
   if readily available, never deliberately damage real media.
4. Check export while preparation active if convenient, ensure original
   export proceeds and proxy queue resumes after idle. Preserve prior
   acceptance; do not repeat full unrelated benchmark matrix just for
   this scoped change. Report Project Media status and relevant
   WFS-PROXY lines, any UI stutter/error. No new acceptance until user
   validates. Final OPT-2.3d / OPT-2 remain open.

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

## Windows retest update (2026-12-02)

User confirms updating the three runtime 0dfcfb1 files and successfully
creating the proxy for 2.mp4 on their machine. Combined with the earlier
two successful missing-SAR sources at 78e79d3, all three reported source
cases have now produced proxies across the successive candidates.
No new WFS-PROXY trace provided yet; selected quantizer, actual pack bytes,
frame count, elapsed time and whether size-triggered retry occurred are
not independently confirmed. Do not infer that the original failure was
proven to be a size limit. User asked to verify GitHub completeness before
continuing. Verified HEAD d2f4fbe, all non-docs blobs identical to runtime
0dfcfb1, all three delivery blobs match, both tested policy/test hashes
match prior recorded results, and six documentation updates present.
GitHub ZIP binary was not independently downloaded. No runtime changes.
Next: inspect the successful creation trace if retained; do not delete
valid cache solely to obtain it. Complete targeted seek/scrub, cache reuse,
foreground cancellation/requeue and project lifecycle checks before
Automatic Proxy Preparation & Status acceptance. Keep accepted rollback
47f8466 and final OPT-2.3d/OPT-2 open.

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
