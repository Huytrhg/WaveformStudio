# OPT-2.3 — Proxy Budget Diagnostics & Adaptive Quality

Date: 2026-12-02 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Branch: feature/b4.3.3-gaussian-glow-filled
Accepted rollback: 47f8466bce01e963e3ed8b9729582a4067692ddb
Previous candidate: 78e79d385e373f0d84893e85b193c9da813189c0
Base docs HEAD: ffa9874e197ae3634377dd69b1098a73fb2891e5
Runtime candidate: 0dfcfb18f33de3f8c9486b19854c01c9a17a938f
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/420bdb9b4db39e883f6b0836f2e4af6059f6b985.zip
Status: ACCEPTED at 0dfcfb1 on 2026-12-02; real q5->9->15 trace and acceptance in OPT2_3_AUTOMATIC_PROXY_PREPARATION_ACCEPTANCE_2026-12-02.md.

## Evidence and scope

At 78e79d3, user reports two of three previously rejected missing-SAR
videos now create proxies. Remaining video log:
```
WFS-PROXY prepare sourceId= 21400e0b
WFS-PROXY sar-unspecified sourceId= 21400e0b policy=verify-source-frames-assume-square
WFS-PROXY unavailable sourceId= 21400e0b reason= encode-failed-or-unsupported-pts ageMs= 23766
```
User confirms the same reason in application UI, and approves Proxy
Budget Diagnostics & Adaptive Quality. Likely remaining long source
2.mp4 is 1920x1080 H.264 60fps,16038 frames,267.3s; log itself has no
path mapping. The old message conflates process failure, rejected
showinfo and a pack exceeding the source cap. Cannot infer actual
cause or size from elapsed time alone. 512MiB/16038 = approximately
33475 bytes per frame. This is a hypothesis, not measured pack size.

## Implementation

- Keep q5 as initial MJPEG quantizer. WfsProxyBudget::classify gives
  cancellation, startup failure, output rejection and timeout precedence.
  SizeLimit requires measured pack > sourceBytes plus explicit
  size-triggered stop or clean exit. Nonzero natural exit alone does
  not establish budget-only failure. Drain available complete log lines
  including after a size stop unless parser already rejected/cancelled.
  Successful completion still requires source SAR evidence if applicable.
- On SizeLimit only, q5 -> q9 -> q15, maximum three encode attempts
  per job. Require unchanged source identity, no cancellation, and
  remaining shared 600000ms encode budget measured across attempts.
  Failed staged pack removed before next attempt; no partial publication.
  No additional concurrent worker. Cancellation/requeue across jobs
  remains existing policy (not a lifetime retry cap).
- Keep original FFmpeg filter, fps_mode passthrough, geometry,
  original source metadata checks, source SAR policy, stamp durations,
  packet indexing, strict half-open lookup and v1 disk format. Check
  first PTS zero and strictly increasing PTS earlier (already required
  by final index). No frame dropping, no reduced resolution, no
  increased resource cap. q9/q15 reduce JPEG image quality only.
- Original published cap 512MiB and total disk budget 2GiB unchanged.
  -fs and 40ms process polling preserved; FFmpeg can overshoot cap in
  temporary staging before stopped, never accept such a pack. Shared
  encode deadline is cooperative, not a strict real-time bound including
  process launch/kill/destructor and separate probe/index phases.
- WFS-PROXY encode-start: q, limitBytes, remainingMs.
  encode-result: q, reason, packBytes, limitBytes, sourceFrames,
  outputFrames, lastEndUs, sourceDurationUs, exitCode, exitStatus, ageMs.
  sourceFrames counts the named pre-scale SAR check only (zero for
  explicit square sources). outputFrames is observed stamps, not
  final packet count. frame-rejected logs stage, expected/n,
  pts/duration and layout flags (source native timebase vs output-us).
  quality-retry: fromQ/toQ and measured bytes. index-rejected logs
  stamp/packet counts and duration. encode-verified after atomic
  publish/reload; existing ready event still reports readiness.
  No raw stderr/path dump. New UI reason flows through existing store.
  Distinguish ffmpeg-start-failed, ffmpeg-exit-failed, encode-timeout,
  source-budget, encode-log-invalid, frame-count-limit,
  unsupported-output-frame-pts-or-layout, empty-frame-output,
  source-frame-sar-evidence-incomplete, unsupported-source-frame-sar-or-layout,
  empty-proxy-pack, invalid-frame-index, invalid-jpeg-pack and existing
  probe/index/storage reasons. A non-size failure does not trigger
  quantizer retry. Existing valid disk cache reuse bypasses encoding.

## Verification executed

Pure C++17 policy:
timelineproxybudgetpolicy.h 63f9c3be4b55c27e756ed8477ffa0f56d51622db
tests/previewseek/test_proxy_budget_policy.cpp 481946caca090918b5a8b59edb2e866ebc3b6970
g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic PASS100152.
g++ -std=c++17 -O1 -g same warnings -fsanitize=address,undefined
-fno-omit-frame-pointer -no-pie PASS100152.
Includes full 128-state stop matrix, retry precedence and 50000
randomized shared-budget/retry cases. Exact tested blobs verified.
Original index header e06af4ed2b21919a22c1fb7f5a06fff50fafebb3
and SAR header aec1584e2a0d1b606eb9697e91ab20e7a75df763 unchanged.

Actual FFmpeg7.1.5, prior generated one-second H.264 1080p60
missing-SAR fixture; use same named source showinfo and original
scale/JPEG encode options. Intentionally small artificial -fs limits
(cap+1), not production 512MiB, demonstrate overshoot/partial output
and quantizer recovery. All observed FFmpeg exit codes 0:

| Cap bytes | q | Pack bytes | JPEG packets | Outcome |
|---:|---:|---:|---:|---|
| 650000 | 5 | 789644 | 56 | over cap; reject |
| 650000 | 9 | 612996 | 60 | fits; exact index passes |
| 650000 | 15 | 470087 | 60 | fits; independent fixture |
| 500000 | 5 | 524443 | 37 | over cap; reject |
| 500000 | 9 | 533372 | 52 | over cap; reject |
| 500000 | 15 | 470087 | 60 | fits; exact index passes |

For 650000-byte fixture even q5 reports 60 source and 60 output
showinfo stamps, but packet count 56; original index validator rejects.
Successful q9/q15 index has60 frames, exact half-open lookup agrees
with linear reference and JPEG marker validation passes. Successful
q9/q15 stamp sequence (n/PTS/duration) equals original uncapped q5
fixture. Actual FFmpeg CLI tests, not execution of Qt process controller.
No tests on user's original long video. No Qt SDK/Windows build here.
Review integration diff and CMake source presence. Delivery exact three
runtime/build blobs: CMakeLists.txt, timelineproxybudgetpolicy.h,
timelineproxystore.cpp. Tests on GitHub. Delivery-only branch, never
merge. ZIP binary not downloaded in this environment.

## Windows retest

Overlay three files on 78e79d3, close app, Run CMake/Clean/Rebuild
Release. Reopen project or start new project to clear session failures.
Do not delete valid existing proxies. Import failed video and leave
idle. Send WFS-PROXY encode-start/result, frame-rejected,
quality-retry, index-rejected, encode-verified/ready/unavailable
as emitted. If budget cause confirmed, expect q5 source-budget and
q9/q15 attempt, or clear terminal budget reason. If different failure,
diagnose from new evidence, do not assume adaptive quality will fix it.
If ready, expect all16038 frames for 2.mp4, check scrub early/middle/end,
reopen cache reused=true and unaffected prior video proxies. Continue
Automatic Proxy Preparation & Status validation, not full OPT-2
acceptance. Preserve 47f8466 rollback.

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
