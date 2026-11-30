# WaveformStudio - conversation handoff and continuation checkpoint

Last updated: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Authoritative development branch: feature/b4.3.3-gaussian-glow-filled
Read this document and docs/OPTIMIZATION_ROADMAP.md before continuing. Fetch
the current branch HEAD and verify the source; this note is not a substitute
for the latest commit. Known working Loading-fix runtime: b9c75a14595197f7838e37a3520f05f6dde4edbb.
Latest tested runtime: dc0d8b00ca25cd06aaa8a6a5e5ddeed74faab35d
(lightweight HUD summary, based on the successful paint optimization
2584cc1). User Windows Diagnostics received: Hybrid GPU 27.8 rolling paint
FPS, 8.376ms average paint, 2359/2391 GPU frames native, zero GPU errors.
See OPT2_1A_HUD_SUMMARY.md and OPT2_1A_HUD_RESULTS_2026-11-30.md.
The user has explicitly accepted OPT-2.1a on 2026-11-30: smoother
Preview and no remaining Loading symptom. Accepted runtime dc0d8b0.
See OPT2_1A_ACCEPTANCE_2026-11-30.md. Current candidate: OPT-2.1b shared
Timeline Spectrum timing/state, based on 0f7596a4e9c3016b1a1ac919b067cf1b3a465a8c.
See OPT2_1B_SHARED_SPECTRUM_STATE.md. Candidate awaiting Windows validation;
accepted OPT-2.1a runtime remains dc0d8b0.

## User agreement and delivery workflow

- Communicate in Vietnamese. Fetch latest HEAD before changing code. Make a
  narrow change on the same development branch; preserve history and do not
  force-push. Verify the published commit.
- Deliver an overlay ZIP containing **only changed/new runtime/build files**
  needed to compile and run WaveformStudio, with repository-relative paths.
  Tests, notes, Markdown, logs and handoff documents stay on GitHub only.
  Verify file identities against the development commit. Never hand over a
  ZIP claimed to exist without actually verifying it. If local source transfer
  is blocked, a GitHub-generated archive of a separate delivery-only tree
  with the exact runtime Git blobs is acceptable; keep it separate from the
  authoritative development branch and disclose it. Do not merge delivery trees.
- The user copies the overlay into the existing source directory in Windows,
  closes WaveformStudio (Qt Creator can remain open), builds Release and runs.
  Clean/Rebuild has already been tested and did not resolve the seek issue;
  it is useful for confirming a changed header/Qt MOC build, not a fix itself.
- User is the Windows Qt 6.12.0 runtime tester. Do not claim Windows builds,
  hardware/driver behavior, visual validation, or QSV tests that were not run.
  Distinguish standalone C++ tests from Qt/D3D11 integration.
- Simultaneous screen recording and running the app causes the user's
  computer to stutter. Request text observations/short Application Output
  excerpts or the existing Diagnostics dialog, not new screen recordings.
- Do not rerun all export benchmarks after each Preview-only patch. After
  Preview acceptance, one QSV smoke test is enough unless new evidence
  requires more. Do not advance to the next roadmap step without acceptance.

## Roadmap and stable baseline

1. OPT-1 Core Performance & Profiling: accepted for user-tested export paths.
   Preserve the bounded loopback TCP raw-video decoder transport and Qt Network
   hotfix at fb9ed0131afaeeb5756cbb5fe1c4d84d52f5a74f.
   User tested 855 frames at 1920x1080, 30fps: libx264 medium 44.61s,
   veryfast 44.62s, Intel QSV 44.12s (previous QSV 63.45s).
   See docs/OPT1_ACCEPTANCE_2026-11-29.md.
2. OPT-2 Preview / Export Consistency: active. OPT-2.1a paused Timeline seek,
   correct frame presentation and associated Preview smoothness: ACCEPTED
   by user on 2026-11-30 at dc0d8b0. Keep this runtime as the stable
   rollback boundary. OPT-2.1b Spectrum sampling/smoothing consistency
   has begun: common 30Hz state candidate awaiting Windows validation. Remaining effects, color, animation and audio
   consistency still pending.
3. OPT-3 GPU Export Acceleration: planned.
4. OPT-4 Long Project Optimization: planned.
5. OPT-5 Stability & Release: planned.

Original baseline review: docs/OPT2_BASELINE_REVIEW_2026-11-29.md, commit
e4209b79a4030844fecc4ea335575710cfa3a37f. The user provided OPT-2.wfsproject,
QSV.mp4 and an earlier screen recording. Baseline showed an intermittently
stale scene after seeking to zero and differences in Spectrum heights. Do
not require old media uploads unless genuinely needed and unavailable.

## OPT-2.1a chronology and evidence

- ee0d223: first QVideoSink timestamp seek gate. Windows paused seeks often
  left Loading/Seeking visible until Play; rejected.
- cdafa27: muted temporary decoder priming after paused-seek grace; not enough.
- 3d1e3e8: allow immediate next decoded frame within bounded timestamp
  allowance; not enough. User confirmed failure after Clean/Rebuild.
- 2af474e: exact rollback of timelineplayback.cpp/.h to e4209b7 (kept OPT-1).
  The user still observed Loading and flicker. Therefore the problem is not
  exclusively the added timestamp gate.
- aed3ccf: read-only WFS-SEEK diagnostics. setPosition reached requested time,
  but position alone did not establish image readiness.
- 606db66: sink-frame gate and repeated-request suppression. Log showed
  correct frame PTS and successful sink acceptance (often 51-125ms), but
  screen sometimes still displayed Loading.
- 52a03f6: independent QImage convertibility preflight. Conversion succeeded
  in the reported examples, but Loading persisted. Do not repeat this
  redundant conversion strategy.
- 716c46e: SpectrumDisplay signals only after its own successful QImage
  commit, not simply a raw QVideoSink event; includes timestamp-checked
  cached-image adoption at initial Timeline entry. WFS-PREVIEW blank/paint
  trace confirms actual widget state. Latest user log showed eight successful
  committed-image seeks, including 0ms on entry in 20ms, and
  blank=false / paint loading=false / hasImage=true. Still visible Loading
  in Hybrid GPU, somewhat less often than before. This log is not proof of
  what the Windows compositor actually showed.
- Decisive A/B test on 716c46e: user changed Renderer from Hybrid GPU to
  CPU fallback without rebuilding. In CPU fallback, Loading appeared
  briefly and disappeared automatically, showing the image immediately.
  Hybrid GPU remained faulty. Focus on presentation (native HWND, DXGI
  Present, cached GPU readback), NOT new timestamp thresholds. Do not infer
  a GPU driver fault from the A/B result alone.
- b9c75a1 (2026-11-30 user feedback): after the GPU still-frame presentation
  update, the user explicitly reported "Đã khắc phục được lỗi Loading...".
  Record persistent Loading as fixed in the user's tested scenario. This is
  user-reported runtime evidence, not an assistant-run Windows test. The
  individual native-resume, correct-scene, renderer-switch, Source Preview
  and QSV regression checks had not yet been separately confirmed.
- Subsequent user feedback: "Tất cả 4 mục hầu như ổn, riêng FPS có vẻ thấp,
  cảm giác có độ giật hình nhẹ". The four-item checklist covered paused
  seek correctness, Play/Pause/Resume and Playhead, renderer/Source Preview
  switching, and Intel QSV H.264 export. Record largely successful functional
  checks with an unresolved subjective FPS/stutter concern. No measured FPS,
  comparison with pre-patch baseline, native path trace, or export timing
  was supplied. Do not infer a verified FPS regression or unconditional acceptance.
- A/B follow-up: user reports Hybrid GPU Preview FPS approximately 20 with
  slight stutter; CPU fallback FPS not visible or obscured, also slight stutter.
  This is HUD paint-rate observation, not a measured unique video/display
  frame rate, and not a comparison with the pre-patch baseline. Stutter in
  both modes increases the priority of shared decoder, QVideoFrame conversion,
  update/paint cadence and Timeline Spectrum/audio work. A GPU-only cause
  is not established or ruled out. Latest full Renderer Diagnostics not yet
  received at that point. The subsequent Hybrid GPU Diagnostics is reviewed in
  docs/OPT2_1A_PREVIEW_CADENCE_REVIEW_2026-11-30.md: 18.9 rolling paint FPS,
  source PTS ~30fps, 823/823 accepted, 262 coalesced updates, conversion avg
  16.202ms, paint avg 12.262ms, background build avg 7.044ms, D3D11 CPU wall
  avg 0.607ms. Cumulative 57.7s includes a ~29.5s gap; do not treat the
  cumulative FPS as steady-state. User report ends before native counters.
  This diagnostic baseline remains the comparison point for the next candidate.
- 2584cc1: user supplied both Renderer Diagnostics after the single-file
  paint optimization. Hybrid GPU 23.5 rolling paint FPS vs 18.9 before
  (+24.3%), paint avg 9.537ms vs 12.262ms (-22.2%), coalesced updates
  92/392 vs 262/823. Native ACTIVE, 304/305 GPU frames native, errors 0,
  DXGI Present avg 0.3036ms. CPU fallback 30.2 rolling paint FPS,
  paint avg 6.706ms, zero GPU scene prep/builds, 591 direct Qt paints.
  CPU report includes earlier cumulative GPU/callback samples; compare
  per-mode reset counters and avoid treating HUD FPS as unique video FPS.
  See OPT2_1A_PREVIEW_PAINT_RESULTS_2026-11-30.md. The user explicitly
  rejected repeating NV12 conversion changes: previous attempt was much
  worse. Preserve current QVideoFrame::toImage/downscale/pacing. No
  conversion rewrite or worker-thread change without explicit approval.
- dc0d8b0: after the HUD summary patch, user supplied Hybrid GPU Diagnostics.
  Rolling paint rate 27.8 FPS vs 23.5 on 2584cc1 and 18.9 on b9c75a1.
  Mean paint 8.376ms vs 9.537ms / 12.262ms. Native frames 2359/2391,
  errors 0, DXGI Present mean 0.2965ms, async Spectrum ring counts zero,
  3477/3477 frame callbacks accepted, zero conversion failures.
  Full Diagnostics remains present. Last native state fallback/off with
  current-frame readback; this may be a paused/transition snapshot but
  transport state is not supplied. The cumulative 241.8s window contains
  >54s gaps and apparently prior/reset render samples (1233 paint samples
  vs 2391 GPU calls); do not treat cumulative callback/paint rates as
  continuous playback FPS or compare all counters as one interval.
  This is a favorable observational result, not a controlled benchmark
  or explicit confirmation of visual smoothness/no Loading regression.
- Final explicit user acceptance (2026-11-30): "Mình đã thấy mượt mà
  hơn rồi, lỗi Loading không còn. Chúng ta có thể nghiệm thu OPT-2.1a".
  This resolves the pending visual/smoothness acceptance. See
  OPT2_1A_ACCEPTANCE_2026-11-30.md. Freeze dc0d8b0 runtime; no further
  FPS work or repeated tests requested for closure.
- After Open Project, saved Source Preview may be restored; ordinary Play
  can play the source without moving the Timeline Playhead. Enter Timeline
  Preview before testing timeline transport. This is a separate existing
  behavior, not established as an OPT-2.1a regression.

## Accepted implementation: GPU still-frame presentation and Preview optimizations

See docs/OPT2_1A_GPU_STILL_PRESENTATION.md for the exact implementation,
validation, test sequence and rollback boundary. The update is based on the
716c46e image-commit checkpoint and retains that handshake.

The native child was hidden for Loading; the old path attempted DXGI
Present before showing the child and accepted success-class HRESULTs such
as DXGI_STATUS_OCCLUDED. Also the asynchronous readback ring may return a
previous composite; a paused frame may have no later paint to retrieve a
new result. These are source-backed risks, not a confirmed driver diagnosis.

The candidate separates the paused/seek presentation path from continuous
playback. Timeline transport intent selects a still mode (including waiting,
not temporary QMediaPlayer priming). Hide native surfaces before painting.
For GPU-capable Bars/Particles with Hybrid GPU selected, use D3D11 to
compose, then synchronously read back that current composite to the Qt widget.
Do not reuse old async results. Existing Qt-only modes remain Qt-only.
Resume the established native DXGI path on Play; show the native child before
Present and require S_OK rather than treating occlusion as successful
presentation. Native failure uses a fresh GPU readback or existing CPU
fallback if rendering fails. No changes to export, Audio mixing, project
format or timestamp gate policy.

Current status: **OPT-2.1a ACCEPTED by user on 2026-11-30.**
Accepted runtime dc0d8b0 retains the b9c75a1 Loading fix, 2584cc1
Preview Paint optimization and lightweight HUD. User reports smoother
playback and no remaining Loading. Observational Hybrid paint rate
18.9 -> 23.5 -> 27.8 FPS, mean paint 12.262 -> 9.537 -> 8.376ms.
CPU fallback 30.2 paint FPS at 2584cc1. Latest GPU report zero errors,
2359 native presents of 2391 GPU frames. See the acceptance and results
documents for scope and metric caveats. Do not reopen FPS work without
new evidence; preserve the accepted runtime and user NV12 constraint.
OPT-2.1b candidate implemented; see its own technical note and test scope.
Do not reopen accepted OPT-2.1a unless an actual regression is observed.
Standalone exact current Gate header and test Git blobs verified and built
on Linux: 2056 checks pass with warnings-as-errors and with ASan/UBSan.
This only covers unchanged timestamp Gate logic; Qt/D3D11 integration has
NOT been built or tested here. No Windows SDK or Qt6 Multimedia is available.
Native presentation and blocking readback may have performance implications;
test paused responsiveness and resumed native mode.

## Next chat: what to do

1. Fetch current HEAD and read this file, OPTIMIZATION_ROADMAP.md,
   OPT2_1A_ACCEPTANCE_2026-11-30.md and OPT2_1B_SHARED_SPECTRUM_STATE.md.
   OPT-2.1a is accepted; OPT-2.1b first candidate delivered, not accepted.
2. Candidate shares a fixed 30Hz project-time FFT sample grid, per-clip
   attack/release and timed Peak Hold between Timeline Preview and Export.
   Source Preview and legacy source export are unchanged. Timeline
   Spectrum bypasses its old 16ms motion smoother; raw overlay envelopes
   retain the old 50ms Preview sampling gate and per-output-frame export
   path. No GPU rendering or NV12 rewrite. Cold seek/large jump warms up
   at most 151 samples per clip (~5s); it is not exact full-history
   reconstruction and may add synchronous GUI work. Raw cache capped
   at 256 timestamps. Repeated position does not advance state.
3. Exact published pure C++ core/test blobs executed on Linux: 25,441
   checks pass, also ASan/UBSan. Qt FrameComposer parity test added but
   not run; no Windows/Qt SDK here. User should install the runtime-only
   overlay, Rebuild Release, compare original OPT-2 project at matching
   times (e.g. 8s, 15s) with a fresh 30fps QSV export. Test Pause/seek,
   continuous playback, CPU/Hybrid, Peak Hold and overlapping Spectrum
   clips after the simple Bars case. Ask for concise observations,
   optionally paired still screenshots, not screen recording. If seek
   is slower, record it; do not undo the Loading fix. No repeated
   three-encoder performance benchmark.
4. Preserve dc0d8b0 as accepted rollback boundary. Do not alter NV12,
   QVideoFrame conversion/downscale, native presentation, timestamp
   Gate, HUD, audio mix/FFT algorithm, or OPT-1 TCP export transport.
   If candidate regresses, roll back only its runtime files (and remove
   the two new headers). No forced CPU fallback or arbitrary amplitude
   correction. Exact raster/overlay consistency remains subsequent work.
5. Update handoff and roadmap after user feedback; do not mark OPT-2.1b
   accepted solely from standalone tests. If old attachments are needed
   and unavailable, request only those files. Keep notes/tests on GitHub
   and deliver exact changed/new runtime files only.
