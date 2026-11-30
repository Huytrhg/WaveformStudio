# WaveformStudio - conversation handoff and continuation checkpoint

Last updated: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Authoritative development branch: feature/b4.3.3-gaussian-glow-filled
Read this document and docs/OPTIMIZATION_ROADMAP.md before continuing. Fetch
the current branch HEAD and verify the source; this note is not a substitute
for the latest commit. Known working Loading-fix runtime: b9c75a14595197f7838e37a3520f05f6dde4edbb.
Latest accepted runtime: 6b067bfaa75b0dc977781bfbc95cfaf63c485e5b.
Shared Overlay Timing & Response ACCEPTED by user on 2026-11-30
after confirming all six checklist items. See OPT2_SHARED_OVERLAY_ACCEPTANCE_2026-11-30.md
and OPT2_SHARED_OVERLAY_TIMING.md.
OPT-2.1b ACCEPTED at 2854e7753bf4aeac17a8f9c96f52b40b90d5bc4e by user on 2026-11-30 after confirming all six
Spectrum Sensitivity checklist items. See OPT2_1B_ACCEPTANCE_2026-11-30.md,
OPT2_1B_SHARED_SPECTRUM_STATE.md and OPT2_1B_SPECTRUM_SENSITIVITY.md.
OPT-2.1a remains accepted at dc0d8b00ca25cd06aaa8a6a5e5ddeed74faab35d.
Its historical Windows Diagnostics: Hybrid GPU 27.8 rolling paint FPS,
8.376ms average paint, 2359/2391 GPU frames native, zero GPU errors.
See OPT2_1A_ACCEPTANCE_2026-11-30.md and OPT2_1A_HUD_RESULTS_2026-11-30.md.
Preserve a506d35 as the positive basic Bars checkpoint, 2854e77 as the
earlier accepted Spectrum checkpoint, and 6b067bf as the latest accepted
runtime/rollback boundary for further OPT-2 work. Current Visual Consistency
candidate based on 6205d1c6658eab6bb7d3332c7eff943e5d0f608c prioritizes
Dancing Particles at user request. See OPT2_VISUAL_SPECTRUM_SHAPES.md.
Shared Bars/Particles shapes, normalized Timeline 1080p design units,
GPU analytic antialiasing, black letterbox and fitted Edge Glow area
implemented. User reports neither Dancing Particles nor Vertical Bars visible
on cf11cb3 (other modes normal). The exact shared shape header reproduced
zero emitted shapes with Qt's empty emit macro. Hotfix renames callback in
both spectrumshapegeometry.h and spectrumrenderer.h to appendShape; full
geometry suite passes with macro defined. See OPT2_VISUAL_SHAPES_QT_EMIT_FIX.md.
Windows verification of corrected candidate pending. No full OPT-2 acceptance.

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
   earlier rollback boundary. OPT-2.1b Spectrum sampling/smoothing,
   per-clip state, Peak Hold and Sensitivity: ACCEPTED by user on
   2026-11-30 at 2854e77. Shared Overlay Timing & Response: ACCEPTED
   by user on 2026-11-30 at 6b067bf for all six reported checklist items.
   Geometry/raster/color/keyframe and overall OPT-2 still open.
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
OPT-2.1b accepted at 2854e77. See OPT2_1B_ACCEPTANCE_2026-11-30.md.
User reports all six final checklist items passed. Do not reopen either
accepted subphase unless an actual regression is observed.
Standalone exact current Gate header and test Git blobs verified and built
on Linux: 2056 checks pass with warnings-as-errors and with ASan/UBSan.
This only covers unchanged timestamp Gate logic; Qt/D3D11 integration has
NOT been built or tested here. No Windows SDK or Qt6 Multimedia is available.
Native presentation and blocking readback may have performance implications;
test paused responsiveness and resumed native mode.

## OPT-2.1b accepted checkpoint

User: "Tôi đã kiểm tra thành công tất cả các mục Spectrum Sensitivity.
Hãy nghiệm thu OPT-2.1b và cập nhật tài liệu bàn giao trên GitHub."

The six-item Windows checklist covered legacy OPT-2 project default 50%,
response at 0/50/100, Save As and reopen, fresh QSV comparison near 80%,
Peak Hold/Lines/Dancing Particles and independent overlapping clips,
and smooth Preview without recurring Loading. This is user confirmation
of the checklist, not separate measured FPS/export timing/pixel parity.
Historical assistant-run pure C++ tests: 25,441 state checks and 47,855
sensitivity checks, both Release and ASan/UBSan PASS (73,296 checks per
configuration). Qt integration tests were added but not run by assistant.
See OPT2_1B_ACCEPTANCE_2026-11-30.md for acceptance scope and limitations.

## Shared Overlay Timing & Response accepted checkpoint

User: "Tôi đã kiểm tra thành công tất cả các mục Shared Overlay Timing & Response. Hãy ghi nhận kết quả và cập nhật tài liệu bàn giao trên GitHub."

User confirmed the six checklist items on runtime 6b067bf: Audio Zoom,
Audio Shake, Exposure Pulse and Glow audio response; Bokeh, Rain Glass
and Particles with Audio Reactive on/off; Pause held for seconds, seek
and resume; multiple effect clips, clip boundaries and some Animation
Keyframes; fresh QSV 1080p30 comparison of response and motion;
Spectrum Sensitivity, smooth Preview and no Loading regression.
This is aggregate qualitative user confirmation, not separate timing
measurements, pixel comparisons, renderer-specific benchmarks or
exhaustive validation. Historical standalone test_overlay_state.cpp:
26,812 checks PASS with optimized warnings-as-errors and ASan/UBSan.
Qt parity tests added but not run by assistant. See
OPT2_SHARED_OVERLAY_ACCEPTANCE_2026-11-30.md for scope, decisions and known limits.

## Next chat: what to do

1. Fetch current HEAD; read CHAT_HANDOFF.md, OPTIMIZATION_ROADMAP.md,
   OPT2_PREVIEW_EXPORT_CONSISTENCY.md, OPT2_SHARED_OVERLAY_ACCEPTANCE_2026-11-30.md
   and OPT2_VISUAL_SPECTRUM_SHAPES.md. OPT-1, OPT-2.1a/b and Shared Overlay Timing & Response
   remain accepted. Stable rollback runtime 6b067bf. Visual Consistency
   candidate not yet accepted. cf11cb3 failed initial Windows display check:
   both shared modes invisible. Apply the two-header Qt macro hotfix first
   (see OPT2_VISUAL_SHAPES_QT_EMIT_FIX.md).
2. User explicitly reports legacy Dancing Particles GPU Preview was a
   simplified rendering and hard to adjust against Export. Wants realistic
   Preview with low resource overhead, plus Visual Consistency work.
   Current candidate: shared pure C++ scene for Bars/Dancing Particles,
   common Qt band color/alpha, round caps/halos/capsule stems, normalized
   Timeline design units based on 1920 wide (same 1080p reference; 720p
   and 4K fixed-pixel features now scale proportionally), GPU SDF coverage
   and existing one-batch/native presentation. Source legacy pixel-unit
   convention retained; its GPU shapes now share CPU geometry at same size.
   Preserve stable pseudo-random placement; cache permutation per thread.
   No new render targets, staging ring, resolution, or full-frame CPU
   Spectrum path in Hybrid. Shader compilation and actual GPU cost
   unverified. Also Timeline black letterbox, fitted Edge Glow area for
   GPU and CPU failure route. No Edge Glow gradient/angle rewrite.
3. For user already on cf11cb3, install two-header hotfix overlay and
   Clean/Rebuild Release; no other runtime edits. If starting from 6b067bf,
   install original seven-file overlay then the hotfix. First verify
   Dancing Particles and Vertical Bars visible in Hybrid and CPU fallback,
   and the other three modes still visible. Only after visibility is
   restored continue the previous Visual Consistency checklist.
   Test single Dancing Particles Timeline clip at same start/position
   with 64 then 128 columns, small/large Particle Size, Thickness, Height,
   solid/gradient, opacity, Glow on/off. Compare Hybrid, CPU fallback and
   one fresh 1080p30 QSV export, with paired stills only if necessary.
   Verify normal Play, paused seek, native path, no Loading and FPS/paint
   overhead (one short Diagnostics snapshot if needed). Compare Bars
   rounded core/halo, band colors and Peak Hold. Check non-16:9 source
   letterbox/Edge Glow and animation keyframe. User should report visual
   alignment and responsiveness, not necessarily exactly 30 FPS.
   No screen recording or repeat all encoder benchmarks.
4. Original standalone geometry tests missed Qt macro context. Reproduced
   regression using exact cf11cb3 header and test with -Demit= (FAIL 16,
   exit 1, first expected nonzero shape count). Corrected exact header
   ef7bc704800755f53121ffefa0ae6ab14c23fbf9 and test
   f3631802a37061a910e3a808387a7fda3a2bda04 exercise empty emit macro:
   2,596,633 assertions PASS optimized C++17 and ASan/UBSan.
   Both runtime callbacks renamed, nothing else. Existing Qt color/
   geometry adapter test not run (Qt/Windows SDK unavailable).
   HLSL compilation/driver/performance not verified. Static scope checks
   video conversion, native setup, Present/readback and Timeline state
   unchanged. If regression roll back seven runtime files to 6b067bf
   and remove new header. Do not revert earlier accepted changes.
5. Remaining Visual Consistency: Edge Glow shader still samples four
   resampled stops and uses its own angle vs CPU cached texture, Bokeh
   circle GPU uses simplified radial shader and async readback vs Qt
   sprite, non-Bars/Particles modes use same Qt renderer but fixed pixel
   details may not scale identically, and keyframe/A/V/end-to-end
   export/Cancel checks. Address only source-backed gaps and user
   observations in narrow steps after current result. Do not claim
   pixel equality or full OPT-2 acceptance; OPT-3 remains pending.
6. Preserve accepted Spectrum/overlay state and Sensitivity, Peak Hold,
   shared FFT, clip clocks, NV12 conversion/downscale, committed-image
   Gate, native playback and fresh still readback, Paint/HUD and OPT-1
   TCP transport. No new project properties. Tests/docs on GitHub only;
   exact runtime overlay. User does Windows testing. Some old attachments
   expired; request only necessary files. Update handoff and roadmap.
