# OPT-2.3 — Proxy SAR Compatibility

Date: 2026-12-02 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted rollback: 47f8466bce01e963e3ed8b9729582a4067692ddb
Previous candidate: 95356a0c0fe329a9d0ab25bfa12b285f6ae6b423
Base docs HEAD: 23bfd7d57b2480d20666c11c9269d2de9df18dd4
Candidate runtime: 78e79d385e373f0d84893e85b193c9da813189c0
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/dd69feee331e7d4ebbef338821e38b60b079ae8e.zip
Status: accepted as part of follow-up runtime 0dfcfb1 on 2026-12-02; two sources passed at 78e79d3, long source at 0dfcfb1. See OPT2_3_AUTOMATIC_PROXY_PREPARATION_ACCEPTANCE_2026-12-02.md.

## Actual user evidence

User reports imported videos reach Ready or Unavailable:
unsupported-timing-or-format at 95356a0. Provided the full ffprobe
-show_streams -show_format JSON for three files (metadata only,
no original video bytes). The video streams are:

| Source | Coded size | FPS | Video duration s | Frames | SAR |
|---|---|---:|---:|---:|---|
| 1.mp4 | 1264x720 | 24 | 13.041667 | 313 | absent |
| 2.mp4 | 1920x1080 | 60 | 267.300000 | 16038 | absent |
| 3.mp4 | 1280x720 | 24 | 8.000000 | 192 | absent |

All H.264, 8-bit yuv420p, progressive, one video stream, no attached
picture, zero container and video stream start, known stream duration
under one hour. No reported rotate/display matrix, HDR/BT2020 indicators.
2.mp4 declares BT709 color space, sRGB transfer and BT709 primaries;
1/3 omit color fields, accepted by the existing inspect rules.
Audio durations differ for 1.mp4 (8.040998s) and slightly for 2.mp4;
video-stream duration, not container/audio duration, remains the
index target. Their FPS and original file sizes are not the reason
for metadata rejection. Original inspect() requires
video.value("sample_aspect_ratio").toString()=="1:1".
Undefined JSON value returns an empty string, so these inputs reject
before FFmpeg encoding. They satisfy the remaining observed metadata
gates. This explains the reported failure but does not establish that
their decoded frames or complete proxy pack pass all later checks.

User approved a small compatibility fix, not removal of SAR checks
or changes to original media, transport, encoder, or resource caps.

## Implementation

- New pure C++17 timelineproxysarpolicy.h: metadata classification
  accepts exactly 1:1 as Square, absent/empty/N/A/0:1 as Unspecified.
  Reject other declared ratios (including anamorphic and malformed).
  JSON type guard rejects non-string present values. Other metadata
  gates unchanged. An explicitly square source keeps the original
  filter chain exactly; existing valid v1 caches reused.
- Only for unspecified SAR, prepend
  showinfo@wfs_source=checksum=0,
  to the original filter chain, before scale and setsar=1. This is
  a non-transforming observation within the same FFmpeg invocation.
  No additional full decode, separate source scan, frame buffer or
  extra concurrent worker. Parse only named source frame lines;
  require sequential frame numbers, progressive i:P, SAR0/1 or1/1,
  <=120000 source frames. 0/1 denotes unspecified, not mathematical
  proof of original display geometry: use square-pixel assumption
  only when no non-square SAR is observed. Explicit non-square,
  malformed raw SAR/layout, numbering reset/mismatch, absent
  evidence, or missing/extra source/output frame counts fail closed.
  Reject any incomplete/failed staging result as before.
- Output unnamed showinfo still uses existing stamp(), including
  exact microsecond PTS/duration, progressive square pixels and
  sequential frame numbers. Require nonempty output and matching
  source count for unspecified SAR, then original packet CSV,
  index/end-duration, JPEG marker, budget and atomic publication
  checks. Cache version/path/identity, original image dimensions,
  source duration, FFmpeg output settings and all caps unchanged.
  No reindex or cache invalidation for existing explicit-square
  sources. No changes to playback, Standby Recovery, compensation,
  Audio Mixer, source/export encoder, project schema or GPU/NV12.
- Add WFS-PROXY sar-unspecified with short sourceId and
  policy=verify-source-frames-assume-square; sar-verified with
  checked count and policy=unspecified-or-square-progressive.
  sar-verified means only that SAR evidence passed, not that the
  complete proxy is Ready. New fail reasons:
  unsupported-source-frame-sar-or-layout and
  source-frame-sar-evidence-incomplete. Original metadata rejection
  reason remains unsupported-timing-or-format. Existing auto queue,
  cancel/requeue and selected-video status handle these outcomes.

## Executed verification

Pure helper/test exact Git blobs:
timelineproxysarpolicy.h aec1584e2a0d1b606eb9697e91ab20e7a75df763
tests/previewseek/test_proxy_sar_policy.cpp 343795dec75d952c29759a1decd57416e1fe1a96
Unchanged original index policy e06af4ed2b21919a22c1fb7f5a06fff50fafebb3.
g++ C++17 -O2 -Wall -Wextra -Werror -pedantic: PASS100031.
g++ C++17 -O1 -g same warnings -fsanitize=address,undefined
-fno-omit-frame-pointer -no-pie: PASS100031. Fixture log mode
PASS100034 per tested fixture. Includes metadata rejection,
raw-frame ratio/progressive/sequence checks, no output substitution,
count correspondence and randomized checks.

Actual FFmpeg7.1.5 synthetic H.264 testsrc2 one-second files generated
with setsar=0 to reproduce omitted JSON SAR and decoded sar:0/1.
Run same proposed named source showinfo plus original output filter/
MJPEG settings; read actual source/output logs, ffprobe packet CSV,
build original index with exact unchanged policy, verify JPEG packet
markers and exact lookup against linear reference.

| Synthetic source | Raw/output/index count | Pack bytes | SAR gate |
|---|---:|---:|---|
| 1264x720 24fps unspecified | 24/24/24 | 387068 | pass |
| 1920x1080 60fps unspecified | 60/60/60 | 844728 | pass |
| 1280x720 24fps unspecified | 24/24/24 | 359522 | pass |
| 1280x720 24fps 4:3 | 24/24/24 | 359522 | reject |
| 1280x720 24fps 1:1 | 24/24/24 | 359522 | pass |

Anamorphic negative fixture deliberately ran the observational chain
to test the frame-level guard; the integrated app would reject explicit
4:3 metadata before encoding. Original explicit-square chain output
compared byte-identical to observed square chain output in this fixture.
Tests used generated samples, not user's actual 313/16038/192 frame
sources. No Qt SDK or Windows integration execution here. Source diff,
CMake source existence and exact tested blob identities reviewed.
Three-file delivery tree matches runtime: CMakeLists.txt,
timelineproxysarpolicy.h, timelineproxystore.cpp. Test files on GitHub.
GitHub-generated ZIP not downloaded/inspected as binary here; do not
merge delivery-only branch.

## Targeted Windows retest

Overlay three files on 95356a0; close app, Run CMake, Clean/Rebuild
Release. No need to clear valid disk cache. Start a new project or
reopen the saved project so failure state is reset. Import 1.mp4 and
3.mp4 first, leave idle, then 2.mp4. Expected new-build sequence:
WFS-PROXY prepare -> sar-unspecified -> sar-verified -> ready.
Ready on all three is desired, not guaranteed. Compare frame counts
313/192/16038. The long 60fps file may exceed the unchanged 512MiB
pack budget (average about 33.5kB/frame); actual encoded size unknown.
Do not raise limit without measured evidence. If unavailable, send
the specific WFS-PROXY reason/log. Verify Ready videos seek/scrub and
play correctly, valid cache reused on project reopen, no regression
in already supported media, and remaining automatic-preparation
checklist. Accept only after user validation; 47f8466 remains rollback.
Final OPT-2.3d and OPT-2 remain open.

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
