# WaveformStudio - conversation handoff and continuation checkpoint

Last updated: 2026-12-04 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Authoritative development branch: feature/b4.3.3-gaussian-glow-filled
Read this document and docs/OPTIMIZATION_ROADMAP.md before continuing. Fetch
the current branch HEAD and verify the source; this note is not a substitute
for the latest commit. Known working Loading-fix runtime: b9c75a14595197f7838e37a3520f05f6dde4edbb.
Latest accepted runtime: 10b0b638a69d32a2649f95ab5cbc88555b3cb956
(OPT-4.3a.1; Build and F1–F4 PASS by user report).
Latest functionally accepted runtime: 312e2e8ded99f3283e9fad6b7731f4bd898f7944 (OPT-4.4d.1 R1–R5 PASS by user report 2026-12-07; I1 retest closes integrated OPT-4.4 functional scope; Build not confirmed). Prior fully accepted rollback 7f2e9978cf0627b87f72272fe251a051d9fe3d36 (OPT-4.4c C1–C5); 39eb4be historical I1 FAIL, I2–I6 PASS. Previous functional rollback 16ab23486c5d96583734866f989c69830366e6c8 (W1–W5 PASS; one prior startup drift reset remains an open cold-start qualification item). Prior functional and audio-only endurance rollback c0e7efe0ac0f1c88a73d4c31fc198a66c527f3ee (E1–E5 PASS). Prior PCM feature checkpoint 4dae42e6040cd942474c6e404fbfd239b6c9e36b has unresolved long-playback drift; 13e005a D1 FAIL, retain for diagnostic comparison only. Prior functional rollback 7169a6d26cf31b5c2f74b86c8952f586151f2e8a (OPT-4.3b.2a H1–H4 PASS). Earlier UI checkpoint 5fafedd (K1–K5 PASS). P6 user PASS; OPT-4.3b functionally accepted. Latest trace measures 8 clips/12 keys rather than a dense workload; carry representative load into OPT-4.5/4.6 before final acceptance. No additional defect reported.
Full-source candidate branch: delivery/opt4.5-endurance.
Current test candidate: 3276855d3b0ec2af12f41ef46b7be35c03873ecd (OPT-4.5), five-file ZIP https://github.com/Huytrhg/WaveformStudio/archive/46892a6b3323a0ccebf604b33493a9437fe38ba5.zip over 312e2e8.
Accepted functional runtime: 312e2e8ded99f3283e9fad6b7731f4bd898f7944 (OPT-4.4d.1), nine-file ZIP https://github.com/Huytrhg/WaveformStudio/archive/a46b6b81147bc4394cf74231c9c0f06acd46784b.zip over 39eb4be. Prerequisite OPT-4.4d seven-file ZIP https://github.com/Huytrhg/WaveformStudio/archive/97eb706cda01cfa53ec117fbe4b683acba3c7df8.zip over 7f2e997.
Accepted functional runtime: 7f2e9978cf0627b87f72272fe251a051d9fe3d36 (OPT-4.4c); nine-file ZIP https://github.com/Huytrhg/WaveformStudio/archive/76377ec0a674092ef83e0b5a2befcc338fa5281e.zip over 16ab234.
Accepted functional runtime: 16ab23486c5d96583734866f989c69830366e6c8 (OPT-4.4b); six-file ZIP https://github.com/Huytrhg/WaveformStudio/archive/edca2663cb8328072cf99c9cd79b30094899ac8e.zip over c0e7efe.
Accepted functional runtime: c0e7efe0ac0f1c88a73d4c31fc198a66c527f3ee (OPT-4.4a.2), six-file ZIP https://github.com/Huytrhg/WaveformStudio/archive/66001b2c0789a53bbc36cb1b3637a79e40671382.zip over 13e005a. Prerequisite 13e005a five-file ZIP over 4dae42e: https://github.com/Huytrhg/WaveformStudio/archive/eac4a9b0a7f4b0d5d68077bd75cd2d043a52a5ae.zip .
Accepted functional runtime: 4dae42e6040cd942474c6e404fbfd239b6c9e36b (OPT-4.4a Audio Cache & PCM Read-ahead). Supplemental long-playback trace: live PCM LRU PASS, 27 sustained drift resets. User confirmed audible foreground interruption; OPT-4.4a.1 authorized and candidate 13e005a delivered. Endurance retest D1 FAIL (31m18s, 3–4 audible interruptions, 1 reset, max pump gap 498.156ms); User confirmed all three audible-event timestamps and authorized OPT-4.4a.2; candidate c0e7efe delivered. Prior D1 FAIL preserved as historical result; c0e7efe E1–E5 user PASS, zero drift resets and audible interruptions. Windows clean Build not separately confirmed. OPT-4.4b W1–W5 user PASS at 16ab234; waveform qualification accepted, one isolated startup reset tracked. OPT-4.4c C1–C5 user PASS at 7f2e997, accepted functional scope. 855 FFT calls in both 30/60fps export, no drift reset in 13 audio epochs. OPT-4.4d 39eb4be tested: I1 FAIL, I2–I6 user PASS, Build remains unconfirmed. Two attached-picture sources rejected, proxy resident coverage insufficient for 23-source export workload, raw FFT reuse measured effective. OPT-4.4d.1 retest R1–R5 user PASS at 312e2e8: 27/27 Ready, no Unavailable/Deferred, 269/269 first cache hits, no seek Loading paint, 393.933s continuous audio service without reset or reported dropout. Integrated OPT-4.4 functionally accepted; Build unconfirmed. OPT-4.5 authorized and candidate 3276855 delivered, Windows L1–L6 pending. Track residual seek-effect latency, long-source memory, mixed endurance and service gaps. Earlier four application-build-only files over 7169a6d: https://github.com/Huytrhg/WaveformStudio/archive/7d4ad2ad6732aed130a2301de6c277e3b0abbc0c.zip .
Latest eight-file overlay: https://github.com/Huytrhg/WaveformStudio/archive/acf3e89e4fa531049872a20c1aff82615565972c.zip over 5fafedd. Never merge the overlay-only tree. Save a backup before saving a new anchored-animation version-8 project; old runtimes cannot read v8.
Apply six changed/new application build files from
https://github.com/Huytrhg/WaveformStudio/archive/8035d4b3232d661b8de28c0bce404002ddf9840c.zip
over 63368b6. The following earlier ZIP is the 63368b6 prerequisite
for anyone still on 10b0b63, not the new UI delivery. The historical
feature branch is behind this full-source lineage; do not silently reset
or force-push it. Apply only the five changed/new application build files:
https://github.com/Huytrhg/WaveformStudio/archive/3bfd09df8b32ec42efe7593ac8a0783bf2ee103c.zip
over 10b0b63. Never merge that archive-only snapshot.
The original OPT-4 sequence is restored from the user-supplied screenshot:
OPT-4.1 Resource Profiling; OPT-4.2a Project Resource Lifecycle & Preview Reset;
OPT-4.2b Proxy Compatibility & Idle Preparation (including accepted .2–.4
follow-ups); OPT-4.3a Fit Timeline & Follow Playhead (accepted with .1);
OPT-4.3b Timeline with many clips and keyframes; OPT-4.4 Audio, Waveform and
FFT; OPT-4.5 Long Playback & Export; OPT-4.6 Regression & Final Acceptance.
P1–P5 at 63368b6 reported working (P4 confirmed via log on 19 clips,
0 keyframes). User approved OPT-4.3b.1 Effect Controls / Keyframe Panel
Refresh before the remaining OPT-4.3b.2 many-clip/keyframe validation.
See docs/OPT4_3B_1_EFFECT_CONTROLS.md. K1–K5, P6 and H1–H4 PASS by user report; OPT-4.4a A1–A5 user PASS at 4dae42e; supplemental endurance trace reveals sustained audio clock drift. Proposed targeted diagnostics before OPT-4.4b. OPT-5 Stability & Release: stress testing, error handling,
project recovery and release preparation. Proposed OPT-5 substeps are
documented in OPTIMIZATION_ROADMAP.md, not yet confirmed or implemented.
Historical notes below retain their original chronology and may contain
outdated status statements; use this checkpoint for current status.
OPT-3 release checkpoint ce50d59 is an ancestor of the current runtime.
Earlier accepted workspace and OPT-2 milestones: 21fdc73, 85ef2c5, d43190b.
Earlier accepted OPT-2.3c: 47f8466bce01e963e3ed8b9729582a4067692ddb.
Earlier accepted OPT-2.3b runtime: 9d7c58606682754b54093022f56306b9f300ee89.
Acceptance: OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md.
Earlier accepted transport checkpoint: fc7ebe863180fb0f2db87015a3598084a8870456.
Keyframes, Animation & A/V Consistency also confirmed OK by user; see
OPT2_KEYFRAMES_AV_ACCEPTANCE_2026-11-30.md.
Prior tested proxy checkpoint: 2acfefe63a79ccf211d71069c15bc81c186d131c.
User confirms very smooth Seek after Proxy ready. Prior promotion runtime
5480e948c5588413f92e9af2610a7d0208ba2779 had residual large-overlap stutter.
Dual Decoder Promotion and Standby Stabilization ACCEPTED at 9d7c58606682754b54093022f56306b9f300ee89;
user confirmed all three targeted retests on 2026-12-01.
Read OPT2_DUAL_DECODER_PROMOTION_ACCEPTANCE_2026-12-01.md, OPT2_3_INSTANT_SEEK_SEAMLESS_PLAYBACK.md,
OPT2_3_INDEXED_PREVIEW_PROXY.md, OPT2_3_DUAL_DECODER_PROMOTION.md and
OPT2_3_STANDBY_STABILIZATION.md. Measured diagnostics checkpoint: d63ab641056c314f8094b6cb012b70dc8e676647.
Measured Boundary Clock Compensation checkpoint: 375d84fe1c229729ba6eedec099118f97e417f89.
One real rate pulse reduced software offset with audio sink retained;
one reused standby fallback remained. Measured recovery 84828b415e38ab430786a516d56d4f1f0bfefcc7:
14/15 promotions across three complete runs, one fresh retry also
failed with adjacent-frame mismatch. OPT-2.3c ACCEPTED at 47f8466bce01e963e3ed8b9729582a4067692ddb:
three complete runs, 15/15 promotions, 18/18 interior cuts without fallback,
continuous audio epochs, five effective compensation pulses, user confirms
smooth video/audio transitions. Direct detour return not independently
successful; fresh recovery succeeded. Read OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md,
OPT2_3_STANDBY_FRAME_BOUNDARY_RECOVERY.md and OPT2_3_STANDBY_DECODER_RECOVERY.md.
Automatic Proxy Preparation & Status ACCEPTED at 0dfcfb18f33de3f8c9486b19854c01c9a17a938f (8/8, 2026-12-02).
Read OPT2_3_AUTOMATIC_PROXY_PREPARATION_ACCEPTANCE_2026-12-02.md and OPT2_3D_FINAL_VALIDATION.md. OPT-2.3 accepted at d1e8163; P1-P6 and subsequent Lines validation complete at d43190b. Current accepted rollback d43190b. Next: WORKSPACE_INTERACTION_POLISH.md, then OPT-3 after user confirms the workspace retest. Prior project-switch symptom not reproduced on retest.
Running Handoff Clock Recovery ACCEPTED by user on 2026-11-30 for all six
final checklist items, including always-on Snap. See OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY_ACCEPTANCE_2026-11-30.md
and OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY.md. Earlier accepted runtime: 0ff628ea3a7c865ef4063f949b25094d57429615.
Previous 3d4f391 transition validation failed; superseded by accepted fc7ebe8.
Timeline overlap handoff / thin clip borders ACCEPTED for seven user items;
brief boundary Loading remains. See OPT2_TIMELINE_OVERLAP_ACCEPTANCE_2026-11-30.md.
Earlier accepted runtime: 69c4a3f09f1718b5e5daa5bb9c1f4c5081613e45.
Filled & Lines Glow Optimization ACCEPTED by user on 2026-11-30 for all seven
final checklist items. See OPT2_FILLED_LINES_GLOW_ACCEPTANCE_2026-11-30.md
and OPT2_FILLED_LINES_GLOW.md. Earlier accepted runtime: bd6a76047a235079d04295774db9224122640ec7.
Edge Glow & Bokeh Visual Consistency ACCEPTED by user on 2026-11-30
after confirming all six final checklist items. See OPT2_EDGE_GLOW_BOKEH_ACCEPTANCE_2026-11-30.md
and OPT2_VISUAL_EDGE_GLOW_BOKEH.md.
Earlier accepted shared Spectrum shapes runtime: a1acc6e2a54e878e8a327c93f9f388037e71cfaa.
Visual Consistency shared Bars/Dancing Particles shapes and Qt emit
visibility hotfix ACCEPTED on 2026-11-30. User confirms both modes visible
in Hybrid GPU and CPU fallback, and all six prior Visual Consistency
checklist items OK. See OPT2_VISUAL_SHAPES_ACCEPTANCE_2026-11-30.md.
Earlier accepted overlay runtime: 6b067bfaa75b0dc977781bfbc95cfaf63c485e5b.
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
accepted Spectrum checkpoint, 6b067bf as the accepted Overlay Timing
checkpoint, a1acc6e as the accepted shared-shapes checkpoint,
bd6a760 as the accepted Edge Glow/Bokeh checkpoint, 69c4a3f as the
Filled/Lines Glow checkpoint, 0ff628e as the overlap/thin-border checkpoint,
and fc7ebe8 as the latest accepted runtime/rollback boundary.
Visual Consistency shared Bars/Particles geometry, normalized Timeline
1080p design units, GPU analytic antialiasing, black letterbox and fitted
Edge Glow area accepted for the user's checklist. Initial cf11cb3 failed
visibility because Qt's empty emit macro removed shape callbacks; two-header
hotfix a1acc6e restores them. See OPT2_VISUAL_SPECTRUM_SHAPES.md and
OPT2_VISUAL_SHAPES_QT_EMIT_FIX.md. Edge Glow & Bokeh Visual Consistency
accepted at bd6a760: shared Qt Export Glow texture, rotation and opacity
with native GPU composition, and shared cached Bokeh sprites/scene in
Timeline Preview and Export. See OPT2_EDGE_GLOW_BOKEH_ACCEPTANCE_2026-11-30.md.
All six user checklist items passed. Filled & Lines Glow Optimization
subsequently accepted at 69c4a3f for all seven reported items. Full OPT-2
remains open (other mode
details as warranted and end-to-end keyframe/A/V/export/Cancel/safe-save
exit criteria). This acceptance update is documentation only.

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

## Historical roadmap and stable baseline (superseded by current checkpoint above)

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
   Shared Bars/Particles, Edge Glow/Bokeh and Filled/Lines Soft Glow also
   accepted for reported cases; Keyframes, Animation & A/V Consistency
   also user-confirmed OK. OPT-2.3 approved; indexed proxy candidate 2acfefe
   pending Windows validation. Remaining visual details as warranted and final OPT-2 exit
   criteria still open.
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

## Visual Consistency shared shapes accepted checkpoint

User: "Dancing Particles và Vertical Bars đã hiển thị trở lại trong Hybrid GPU và CPU fallback. Và mình cũng đã tự kiểm tra checklist Visual Consistency trước đó. Mọi thứ ok rồi nhé"

User confirms visibility in both renderers after the two-header hotfix,
and all six prior Visual Consistency checklist items: particle geometry
and controls; gradient/opacity/glow; 64/128 columns and smoothness;
Dancing Particles comparison with QSV 1080p30; Bars/Peak Hold/Edge Glow;
Pause/seek/Resume without Loading. Aggregate qualitative report, not
separate FPS, GPU diagnostics, pixel difference, shader execution or
export-time measurements. See OPT2_VISUAL_SHAPES_ACCEPTANCE_2026-11-30.md for scope.
Exact pure C++ corrected geometry and test blobs passed 2,596,633 checks
optimized and ASan/UBSan with Qt-like empty emit macro. Qt integration
tests and HLSL/Windows runs not performed by assistant. Preserve the
regression test and avoid Qt keyword macro collisions in future code.

## Edge Glow & Bokeh Visual Consistency accepted checkpoint

User: "Tôi đã kiểm tra thành công tất cả các mục Edge Glow & Bokeh Visual Consistency. Hãy nghiệm thu và cập nhật tài liệu bàn giao trên GitHub."

User confirms all six checklist items for bd6a760: Edge Glow gradient
(5+ stops), Gradient Speed and Spread; Bokeh Circle/Hexagon/Heart,
Gradient/Blur/Glow; typical and near-100 Bokeh count and smoothness;
Hybrid GPU/CPU fallback/QSV 1080p30 comparison; combined Bars/Dancing
Particles with Glow and Bokeh; Pause/Seek/Resume without Loading.
This is aggregate qualitative Windows confirmation, not new per-item
measurements, GPU path counters, texture upload counters, CPU/GPU
utilization, pixel diffs or encoder timings. Historical pure C++ visual
math test: 1,056,029 assertions PASS optimized and ASan/UBSan with
Qt-like macros. Qt cache/sprite tests added but not run by assistant;
no assistant-run Windows/HLSL test. See OPT2_EDGE_GLOW_BOKEH_ACCEPTANCE_2026-11-30.md.

## Next chat: what to do

1. Fetch current HEAD and read CHAT_HANDOFF.md, OPTIMIZATION_ROADMAP.md,
   OPT2_PREVIEW_EXPORT_CONSISTENCY.md, OPT2_VISUAL_EDGE_GLOW_BOKEH.md and
   OPT2_EDGE_GLOW_BOKEH_ACCEPTANCE_2026-11-30.md,
   OPT2_FILLED_LINES_GLOW.md, OPT2_FILLED_LINES_GLOW_ACCEPTANCE_2026-11-30.md,
   OPT2_TIMELINE_OVERLAP_ACCEPTANCE_2026-11-30.md,
   OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY.md and OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY_ACCEPTANCE_2026-11-30.md.
   OPT-1, OPT-2.1a/b, Shared Overlay Timing & Response, shared Spectrum
   shapes, Edge Glow & Bokeh, Filled & Lines Glow, Timeline overlap/thin
   borders and Running Handoff Clock Recovery (including Snap) accepted
   for reported scenarios. Earlier accepted runtime fc7ebe8; no persistent
   Loading in that checklist, not a gapless guarantee. Latest accepted
   runtime 0dfcfb1 includes Automatic Proxy Preparation & Status and prior
   OPT-2.3b/2.3c stabilization, continuous playback/clock compensation/recovery.
   Keyframes/Animation/A/V also confirmed OK; read OPT2_KEYFRAMES_AV_ACCEPTANCE_2026-11-30.md.
   OPT-2.3 approved; read OPT2_3_INSTANT_SEEK_SEAMLESS_PLAYBACK.md and OPT2_3A_FRAME_CACHE.md.
   Read OPT2_3_ACTIVE_PRELOAD.md and OPT2_3_INDEXED_PREVIEW_PROXY.md.
   Prior 2acfefe proxy Seek/scrub confirmed very smooth.
   OPT-2.3b accepted at 9d7c586: all three targeted retests passed.
   Read OPT2_DUAL_DECODER_PROMOTION_ACCEPTANCE_2026-12-01.md; preserve this rollback.
   Do not rerun old acceptance checklists merely to record prior results.
   Preserve root Waveform Lines Doc.md; review if relevant to future scope.
2. OPT-2 complete at d43190b (including the accepted Lines response); workspace U1-U5 and Timeline T1-T4 accepted. Start future OPT-3 work from 21fdc73, preserve accepted Preview/Export appearance, transport, source timing, and safe saving. Read the latest acceptance sections and inspect current Export/renderer sources before selecting an optimization. OPT-3 implementation not started.
3. Preserve accepted Edge Glow: shared EffectOverlayRenderer::prepareGlow,
   512x512 premultiplied Qt conical/radial-mask image, all stops, strength,
   wrapped rotation, fitted area and screen blend. Persistent BGRA shader
   texture uploaded when QImage cacheKey changes; no extra full-frame
   readback. Actual stops/radius/rounded aspect cache identity.
   Cumulative Glow cached texture uploads Diagnostics (not live HUD).
   User has not supplied new counter readings or numeric performance;
   do not invent them or require them solely to reopen this checkpoint.
   Animated texture properties can rebuild; CPU/GPU filtering may differ.
4. Preserve accepted Timeline Bokeh shared cached 128x128 sprites and
   scene/motion/alpha for all shapes in existing Qt background during
   Play and stills. Intentional removal of old Timeline circular async
   overlay readback; not forced CPU Spectrum. Legacy Source circular
   GPU route remains. Dense sprite CPU cost unmeasured quantitatively.
   Keep prior shared FFT/overlay clip clocks and state. Preserve
   accepted Dancing Particles faithful round shapes, Bars, normalized
   1920 design width, Qt macro-safe appendShape, Sensitivity, Peak Hold,
   native D3D11, committed-image gate/fresh still readback, NV12
   conversion/downscale, Preview Paint/HUD and OPT-1 TCP transport.
   Preserve accepted Filled/Lines exact sliding-window blur, reusable
   thread-local buffers, original geometry/radius and corrected strength
   composite. Preserve accepted strict paused seek, bounded running handoff
   recovery, independent 400ms boundary hold and always-on Snap with Shift
   bypass. Rollback only implicated future changes to fc7ebe8; 0ff628e,
   69c4a3f, bd6a760 and a1acc6e are earlier accepted boundaries.
   No FPS chasing or speculative transition rewrites.
5. Keep docs/tests on GitHub and exact changed/new runtime-only delivery
   archives for code changes. Windows user validation; distinguish
   measurements, user reports, standalone assertions and unrun Qt tests.
   No screen recording while app runs, no unnecessary repeated encoder
   benchmarks. Some prior attachments expired; request only needed
   files if unavailable. Update handoff and roadmap on meaningful results.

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

## Workspace acceptance and Timeline Selection / Ripple Delete follow-up (2026-12-02)

User confirms U1-U5 PASS on 85ef2c5ab48565e03b54e99e765daa3fe5f0609f. Accepted workspace rollback now 85ef2c5; OPT-2 remains accepted at d43190b. New requests: thin white Audio selection outline like Video without inward waveform border; gap Ripple Delete like Premiere. Candidate 21fdc737949b5858b50c8af249cdece405c18217: exterior selected-only Audio outline, bounded gap selection/context Ripple Delete/Shift+Delete, selected-clip Ripple Delete extended to reciprocal linked partners. Same-track suffix plus linked partners only, no all-track ripple; locked/conflicting destinations reject atomically. Four-file overlay https://github.com/Huytrhg/WaveformStudio/archive/a6772a6583adca8c38d6dd20c4a5098e96f2c4bc.zip on 85ef2c5 (delivery-only, never merge). 35026 standalone checks PASS each optimized and ASan/UBSan. Qt integration tests added but not run; Windows validation pending. See TIMELINE_SELECTION_RIPPLE_DELETE.md. OPT-3 not started.

## Timeline Selection & Ripple Delete acceptance (2026-12-02)

User confirms T1-T4 PASS on 21fdc737949b5858b50c8af249cdece405c18217, with no additional issue in the report: synchronized Video/Audio selection outline without shrinking the waveform, gap Ripple Delete via context menu and Shift+Delete, linked clip Ripple Delete/Undo/Redo/locked-track protection, and Save/Open plus playback through the edited cut without observed A/V mismatch. Accept this runtime as the latest rollback and starting baseline for the next phase. Workspace U1-U5 remain accepted at 85ef2c5; OPT-2 remains accepted at d43190b. The scope remains same-track ripple plus linked partners, not all-sequence sync-lock ripple. This is user-reported Windows validation, not independent Qt execution, pixel measurement or a new export performance benchmark. No runtime changes or new build package for this acceptance. OPT-3 GPU Export Acceleration is the next planned phase, ready to begin when requested; implementation has not started.

## OPT-4.3b.1 delivery — 2026-12-04
Runtime 5fafedd62845fbc22d417572804be5f7776d9a96; six-file overlay https://github.com/Huytrhg/WaveformStudio/archive/8035d4b3232d661b8de28c0bce404002ddf9840c.zip over 63368b6. 200267 standalone policy checks each optimized and ASan/UBSan PASS; exact tested hashes verified. Qt/Windows build, UI and playback tests pending. Accepted rollback remains 10b0b63. See OPT4_3B_1_EFFECT_CONTROLS.md. K1–K5 then P6, no OPT-4.4 before acceptance.

## OPT-4.3b.1 functional acceptance and OPT-4.3b.2 validation — 2026-12-04

User report for runtime 5fafedd62845fbc22d417572804be5f7776d9a96:
- Build: not confirmed (preserve the report as given).
- K1 Panel & Layout: PASS.
- K2 Keyframe Editing: PASS.
- K3 Timeline & Preview Synchronization: PASS.
- K4 Undo/Redo & Save/Open: PASS.
- K5 Regression & Export: PASS.
- Note: all checks passed; no additional issue reported.

Functional acceptance of OPT-4.3b.1 only. Use 5fafedd for remaining P6 / OPT-4.3b.2, with 10b0b63 retained as the earlier fully accepted rollback. No new application changes, build package or independent Qt test execution. Full OPT-4.3b remains open.

P6 suggested workload: work on a Save As copy, aim for roughly 50–100 total clips and 100–300 keys (not strict acceptance thresholds). Create a short animated Video clip with two or three keys per property, duplicate with Ctrl+D (existing duplicate copies clip animation), and verify a duplicate retains keys. Include an animated effect clip if practical. Enable Help > Long Project Profiling (5 s). Exercise 30–60 seconds of detail-zoom playback, 30–60 seconds of Fit/zoom/scroll/seek and editing with Effect Controls, then pause and stop profiling. Verify Undo/Redo, Save/Open and a short export including animated clips. Send WFS-OPT4.1 start/sample/stop lines, actual counts and observed responsiveness/errors; no need to compute metrics. Assess candidate ratio, mean/max paint, stable-playback index rebuild deltas, memory and keyframe behavior. No numeric FPS gain or leak-free claim without comparative evidence. Advance to OPT-4.4 only after P6 acceptance; record Build confirmation separately if available.

## P6 defect report — 2026-12-04
User reports most checks pass on 5fafedd but Split repeats keyframe animation on the right clip and Trim stretches key times. Log has 40 samples over 192255 ms, 12 clips and 30 keyframes at stop, 1485 paints, 15678 universe, 8478 candidates, 9264004300 total paint ns, 22027100 max ns. At 135–140 s counts change 10/18 to 12/30; this is consistent with copied animation but does not identify the exact operation. P6 remains open. Fix only Split/Trim timing and validate both Video and Effect curves, linked A/V, persistence and shared Preview/Export sampling before advancing.

## OPT-4.3b.2a delivery — 2026-12-04
See docs/OPT4_3B_2A_KEYFRAME_TIMING.md. Runtime 7169a6d26cf31b5c2f74b86c8952f586151f2e8a, overlay https://github.com/Huytrhg/WaveformStudio/archive/acf3e89e4fa531049872a20c1aff82615565972c.zip (eight build files). 259487 pure C++ checks PASS optimized and ASan/UBSan; Qt build/runtime pending. Preserve earlier accepted rollback 10b0b63 and UI baseline 5fafedd. P6 still open.

## OPT-4.3b.2a functional acceptance — 2026-12-04
User reports "Đã đạt" in response to H1–H4 checklist on runtime 7169a6d26cf31b5c2f74b86c8952f586151f2e8a, interpreted as functional PASS for the four groups. Separate Build result not supplied; no new independent Qt/Windows tests. New WFS-OPT4.1 log: 21 samples over 99776 ms, initial 10 clips/18 visible/18 stored keys, at 10002 ms 12/18/30, at 40003 ms 14/30/42 and stable through stop. First count change supports intended hidden-key behavior after Split; exact edit operations not explicitly logged. Stop paint counters: 915 events, 11460 universe, 5520 candidates, 6240 drawn, 6339290000 total ns, 19883100 max ns; mean 6.928 ms, candidate reduction 51.832%. Sampled frame cache maximum 20736000 bytes, 8/8 proxies ready, process peak working set 441421824 bytes. One QWidgetWindow panelWindow top-level warning; no corresponding user-reported symptom. Log includes Playback, two successful promotions (one from gap), but no Export or active effectItems; H4 accepted on user report, not independent parity proof. Workload peaked at 14 clips/30 visible keys, below the suggested P6 representative workload of roughly 50–100 clips and 100–300 keys (suggestions, not hard thresholds). Preserve earlier accepted evidence; P6 remains open for one representative workload on 7169a6d, no OPT-4.4 implementation yet. Docs-only acceptance, no runtime changes or new ZIP. Historical feature branch not moved; continue full-source delivery lineage, verify head before new work.

## P6 acceptance — 2026-12-04
# OPT-4.3b / P6 functional acceptance — 2026-12-04

User explicitly reports "P6 ổn. Tôi gửi log và profile nhé" after prior H1–H4 acceptance. Accept P6 and close OPT-4.3b in reported functional scope at 7169a6d26cf31b5c2f74b86c8952f586151f2e8a. Latest accepted functional baseline for OPT-4.4 is 7169a6d. Separate Build PASS not supplied; user runtime log shows Qt 6.12.0 and Windows 11 Version 26H2, not a separately verified clean build. Preserve earlier fully accepted Build/F1–F4 rollback 10b0b63. No application changes.

## Evidence from p6.txt

WFS-OPT4.1: complete start/stop, 37 samples in 176672 ms. Timeline remained 8 clips, 4 tracks, content end 32000 ms (display duration 60000 ms). Keys grew from 0 to 12 visible/12 stored (one animated video clip in playback plan), no active effectItems. Thus no representative dense workload measured; earlier keyframe fix retest peaked at 14 clips/30 visible/42 stored. Suggested 50–100 clips and 100–300 keys were not hard acceptance thresholds. Functional acceptance follows the user report; no claim that performance at those larger counts has been verified. Proposed sequencing decision: carry representative long/dense workload into OPT-4.5/4.6 instead of holding OPT-4.4, retain requirement before final OPT-4 acceptance.

Paint: 1006 events, universe 8048, candidates/drawn 2850, total 2927601800 ns, max 13675300 ns; mean 2.910 ms, 5198 candidate visits avoided (64.587%). Universe is theoretical unfiltered candidate count, not a measured old-runtime benchmark. Index 85 rebuilds, 2837800 ns total; from 90005 to 100015 ms 241 paints, 1.792 ms mean, zero new rebuilds. Zoom and Follow exercised; two manual-scroll suspension/idle-timeout recovery pairs; three handoff promotions at 8000/16000/24000 ms (2 ms each; first live frame 57/60/63 ms). One QWidgetWindow panelWindow top-level warning recurs; no related user-reported symptom; track for OPT-5 unless functional issue reported. Whole-file 227 proxy-hit read measurements (median 4 ms, p95 6 ms, max 11 ms); 229 cache-paint-start measurements (median 17 ms, includes final seek debounce). No claim of actual display FPS or acoustic latency.

Memory: sampled working set 279.3 MiB start, 425.8 MiB highest sample, 235.3 MiB stop; sampled private commit 264.5/406.8/226.5 MiB. Reported process peak 461910016 bytes (440.5 MiB). Frame cache max sample 62208000 B (59.3 MiB) under 134217728 B limit; proxies 8/8 ready, audio sources 5/5 ready and PCM disk 7680000 B. History capped at 100 states during this run. No monotonic memory growth observed, not proof of leak-free long sessions.

## Export profile

Intel QSV H.264 1920x1080@30, 32 s / 960 frames, total 30.66 s, 31.31 fps, real-time 1.04x. Render/encode 29.90 s. Per frame decode/read 9.040 ms, FFT/read 0.024 ms, compose 10.983 ms, encoder pipe 10.993 ms. Direct 721/960, held 0; raw frames 960, decoder and encoder each 7962624000 logical RGBA bytes. Four regular decoder starts, zero recovery starts. Receive buffers 8 fresh/952 reused, canvas 1 fresh/238 reused. Profile, canvas and copy accounting PASS. CPU QPainter compositor, FFmpeg software RGBA decoder, QSV encoder; this is not fully GPU compositing. No active effectItems in timeline profile; do not generalize FFT cost to Spectrum/effect-heavy projects. No controlled old/new benchmark, pixel-difference or independent Qt/Windows test. Export report supports successful short export, not long-project endurance.

## Next scope

OPT-4.4 Audio, Waveform and FFT: ready to start when requested, from 7169a6d/full-source delivery lineage. Proposed first step: inspect existing audio disk PCM/cache and read-ahead, waveform peak generation/viewport drawing, FFT data access and repeated work; identify bounded-memory and latency bottlenecks with diagnostics before changing algorithms. Preserve accepted playback clock, linked A/V, Proxy, animation timing and Preview/Export audio-reactive parity. Do not optimize FFT solely because it appears in roadmap: current short no-effect export already reports very low FFT/read cost. OPT-4.5 long playback/export and OPT-4.6 final acceptance remain open. OPT-5 Stability & Release unchanged.

Docs-only checkpoint; no runtime ZIP or rebuild. Historical feature branch remains untouched. Verify full-source head and exact runtime delta before new work.

## OPT-4.4a delivery
See docs/OPT4_4A_AUDIO_PCM_CACHE.md. Runtime 4dae42e6040cd942474c6e404fbfd239b6c9e36b, overlay 7d4ad2ad6732aed130a2301de6c277e3b0abbc0c. 7169 pure C++ checks PASS optimized and ASan/UBSan. Windows build and A1–A5 pending. Prior accepted runtime 7169a6d unchanged. Full-source candidate lineage only; historical feature branch untouched.

## OPT-4.4a acceptance
# OPT-4.4a functional acceptance — 2026-12-06

User report for runtime 4dae42e6040cd942474c6e404fbfd239b6c9e36b: Build not confirmed; A1 Long Audio Cache PASS, A2 Playback & PCM Read-ahead PASS, A3 Memory & Project Lifecycle PASS, A4 Audio & A/V Regression PASS, A5 Preview & Export PASS. Accept functionality in reported scope. Previous functional rollback 7169a6d; prior separately Build-confirmed rollback 10b0b63. No application changes, no ZIP or rebuild.

## Evidence
Uploaded Pasted text.txt, 145140 bytes, SHA-256 edb02ce4d7568e698c1a7bac6f6953d49b22fbf5f2481a2ff9a53a689289eafc. 36 WFS-OPT4.1 records (start and 35 samples), through 175016 ms; no stop record. All profiling samples paused. Playback/seek logs precede start. Cumulative PCM counters at start persist to first reset, not deltas over the profiling period.

A1: six audio sources prepared/ready without failure; nhac.mp3 PCM 870407248 B (830.085 MiB), 4533.371 s at 48000 stereo Int16, about 75m33s, exceeds old 512 MiB cap by 62.13%. Timeline seek/play near 4407445 ms (73m27s). Aggregate ready PCM 945925796 B (902.105 MiB, 22.024% of 4 GiB cap). Reopen reconstructs three used sources, including identical-size long source, aggregate 904532784 B. At 135–140 s scanning; ready 3/3 by 145.004 s, no queued/scanning. Exact decode duration not recorded.

A2: pre-profiling cumulative 2769 read requests, 10629120 requested B, 2746 block hits, 64 misses, 97.7224% hit rate over 2810 block lookups, loaded 12288000 B. Read time 23622100 ns total, 0.369095 ms/miss, max 0.9791 ms. Playback mixer 2010 calls, total 645269900 ns, mean 0.321030 ms, max 2.3838 ms; 20 ms/chunk, 1.605% mean chunk-duration ratio (not CPU utilization). No read/request failures or observed underrun transitions. 64 resident blocks, peak 12288000 B (11.71875 MiB), zero evictions; RAM cap reached but runtime eviction not exercised. Synthetic policy tests covered eviction. No controlled same-workload old/new benchmark; no inference of physical disk latency from cached file operations.

A3: two WFS-OPT4.2a project-reset snapshots both zero sources, ready disk bytes, regions, peaks, resident blocks/bytes and PCM counters; no sink, pending or decode active. First reset between 80.001 and 85.001 s; next open between 130.001 and 135.001 s. Ready PCM counters zero indicate logical release, not independent disk file inspection. Sampled process working set start 156.52 MiB, pre-reset 161.11 MiB max, first post-reset 146.73 MiB, final 148.36 MiB. Private commit 122.625 -> 109.262 MiB across reset. Reported process peak 226.13 MiB. No monotonic growth observed; not proof of no leak. Handle count fluctuates, not directly attributable to PCM. Only 32 paint events during idle/restore (mean 4.63 ms, max 9.465 ms, 9242 waveform columns); no heavy playback paint or many-clip benchmark.

A4: 8 play requests, 10 audio sink starts/stops (6 transport, 2 regions-changed, 2 not-playing). 42 valid audio-clock observations, all gap/audio-only phase, audioError=0, audioMinusTimelineUs -61000..0, median -34000; no sustained drift-reset. This is software audio vs Timeline clock, not measured acoustic or video A/V sync; no active video/effect items. Three recurring QWidgetWindow panelWindow top-level warnings; no user-reported symptom. Track in OPT-5 unless functional issue appears.

A5: accepted per user report; attachment contains no Export profile, no active effectItems, zero spectrum/activity mix calls. Cannot independently establish reactive effect or Preview/Export parity from this trace.

## Next
OPT-4.4b Waveform Optimization ready from 4dae42e; no implementation yet. Inspect peak generation (100ms bins), raster sampling on zoomed-out columns, visible viewport/dirty-region work, source-time offsets and memory. Preserve audio PCM, mix, A/V clock and export. User acceptance covers A1–A5; carry live LRU eviction, sustained mixed A/V/effect workload and long/dense stress to OPT-4.4d/4.5/4.6. Build remains unconfirmed. Historical feature branch unchanged; use full-source delivery lineage. No new application ZIP.

## Supplemental endurance — 2026-12-06
See OPT4_4A_ENDURANCE_2026-12-06.md. Live PCM LRU verified over 1558 evictions with zero errors, resident cap 11.72 MiB, hit rate 98.53%; short QSV export 25.52 s/855 frames, accounting PASS. But 26m45s audio-only playback had 27 sustained drift resets, up to 710ms at reset. Historical A1–A5 PASS retained; do not claim long-playback stability. Proposed OPT-4.4a.1 clock diagnosis before OPT-4.4b, not yet authorized/implemented. Build not confirmed. No runtime changes.

## User confirmation of audible symptom — 2026-12-06
In response to the question about audible interruptions, slight stutter or skipped audio during the long playback and whether the application was minimized, the user confirmed an audible symptom and stated WaveformStudio was not minimized and remained on top ("có, tôi không có thu nhỏ WaveformStudio vẫn để nó ontop"). Exact type, timestamps and correlation with each reset were not supplied. This confirms a user-observable playback problem in the tested foreground scenario; it is not a log-only issue. Minimization is not required to reproduce it. No conclusion about other applications, OS scheduling, audio endpoint clocks, power state or root cause. Preserve PCM LRU PASS and prior functional A1–A5 results; long-playback stability remains open. Prioritize proposed OPT-4.4a.1 before OPT-4.4b: instrument pump/tick intervals, sink accepted/queued bytes and processed clock, state/error transitions, and actual transport time; diagnose and then apply a targeted correction without hiding resets or weakening sync thresholds. Retest on same long audio/effect workload and real-video A/V regression. Aim for zero sustained drift resets and no audible interruptions during a comparable >=30 minute uninterrupted run. No implementation authorized explicitly in this message; docs-only symptom confirmation, no new ZIP or build claim.

## OPT-4.4a.1 delivery
See docs/OPT4_4A_1_AUDIO_CLOCK.md. Candidate 13e005a9d0d8dddb955e3bb4f3a9fef6048d9f9f; archive eac4a9b0a7f4b0d5d68077bd75cd2d043a52a5ae. User authorized implementation; pure policy tests PASS 1832519. No Windows build or long playback acceptance yet. Preserve old thresholds and PCM cache. Await D1–D5, especially >=30min same workload and actual-video regression. Earlier proposal notes are historical. No OPT-4.4b changes.

## OPT-4.4a.1 Windows retest — 2026-12-06
See OPT4_4A_1_RETEST_2026-12-06.md. 31m18.618s uninterrupted transport, 3–4 audible interruptions reported, 1 reset versus prior 27 (different workload). D1 FAIL; three step-like clock losses correlate with >200ms pump-gap counter increases, max pump gap 498.156ms. PCM/accounting and observed diagnostics valid; D2/D3 partial, D4 activity only, Build unconfirmed. Proposed OPT-4.4a.2 dedicated audio service pending authorization; no runtime change. Prior candidate delivery and pending-retest statements above are historical.

## User confirms audible-event timing — 2026-12-06
User explicitly confirms that all three reported step-loss times match the audible interruptions (07:05, 13:37, 18:52 from Play; run 2 elapsed 425581, 817662, 1132811 ms). This corroborates the user-observable significance of the three measured clock losses of approximately 270, 230, and 269 ms, and their association with newly observed >200 ms pump-gap intervals. It does not prove which GUI/OS/backend operation stalled service or establish native starvation at an exact callback. A possible fourth audible event remains unverified. D1 remains FAIL. Prioritize proposed OPT-4.4a.2 GUI-independent audio service with bounded buffers and separate scheduling telemetry; retain PCM cache acceptance, transport policy and drift threshold. This message confirms symptom timing only; no new implementation, runtime or ZIP. Build unconfirmed, D2-D4 not fully accepted.

## OPT-4.4a.2 delivery
See docs/OPT4_4A_2_AUDIO_SERVICE.md. Runtime c0e7efe0ac0f1c88a73d4c31fc198a66c527f3ee, archive 66001b2c0789a53bbc36cb1b3637a79e40671382. Dedicated worker owns sink and playback cache; 48/16 blocks preserve 64-block resident limit; 180038 standalone checks PASS. Build and E1–E5 unconfirmed. No actual Qt backend test; carry unresolved dense workload and OPT-5 warnings. Prior candidate 13e005a is not endurance accepted. Historical proposal notes above are not current status.

## OPT-4.4a.2 acceptance — 2026-12-06
See OPT4_4A_2_ACCEPTANCE_2026-12-06.md. E1–E5 user PASS at c0e7efe, Build not confirmed. User 30m40s, log 30m58.329s continuous audio-only playback. Six >400ms GUI gaps while worker max108.866ms, minimum sampled queue120ms, zero resets/interruptions/read-write failures. 447 profile records, both PCM partitions reach their 48/16 caps later; two clean logical resets. Export 2556 frames/72.23s, accounting PASS. Functional closure; longer mixed A/V/effect and dense project evidence carried forward. OPT-4.4b ready, not started. No runtime change. Prior pending and proposed statements above are historical.

## OPT-4.4b delivery — 2026-12-06
See docs/OPT4_4B_WAVEFORM.md. Candidate 16ab23486c5d96583734866f989c69830366e6c8, archive edca2663cb8328072cf99c9cd79b30094899ac8e. Exact header/test hashes verified, 119811 standalone checks PASS. Qt fixture adapted but not executed; no Windows build claim. Keep independent audio worker unchanged. Await W1–W5 and waveform/paint telemetry. Larger dense/keyframe and mixed endurance remain for OPT-4.4d/4.5/4.6.

## OPT-4.4b acceptance — 2026-12-07
See OPT4_4B_ACCEPTANCE_2026-12-07.md. W1–W5 user PASS at 16ab234; Build unconfirmed. 75min waveform scan2.372s, seven shared envelopes2.33MiB, paint mean2.895ms, waveform0.259ms/paint, two logical resets. One initial-Play drift reset at1.398s with healthy worker/queue is an open startup check, not demonstrated recurring long-run starvation. No later resets, zero read/write failures, cache cap retained. Export3805 frames/88.03s, accounting PASS. OPT-4.4c ready, not implemented. Keep long mixed endurance, repeated first-Play checks and dense workload for final qualification. No runtime change. Earlier pending statements are historical.

## OPT-4.4c delivery — 2026-12-07
See docs/OPT4_4C_AUDIO_ANALYSIS.md. Candidate 7f2e9978cf0627b87f72272fe251a051d9fe3d36, archive 76377ec0a674092ef83e0b5a2befcc338fa5281e. Exact tested blobs verified; 118726 standalone checks PASS, zero observed FFT/RMS numerical differences. Qt image fixtures added but not executed. Preserve accepted worker, waveform, source mode, effect response and export rendering. Await C1–C5, same-project 30/60fps export and analysis accounting. Cold-start drift and long mixed/dense workload remain open for later validation. Earlier pending/proposed notes historical.

## OPT-4.4c acceptance — 2026-12-07
See OPT4_4C_ACCEPTANCE_2026-12-07.md. C1–C5 user PASS at 7f2e997; Build unconfirmed. Two exports 855/1709 frames, both855 FFT calls, all accounting PASS. Preview19553 cumulative FFT calls, 30Hz sustained mixed run263.677s, no reset/idle/PCM errors, two logical resets. Remaining measured costs: Bars >50% render, paused scrubbing1359 FFT calls in4.951s; startup latency without reset, 4/7 held frames and distinct source analyzer RAM warrant targeted validation. No matching baseline export in attachment, no measured Lines/static-only export qualification. OPT-4.4d ready, not started; no runtime changes. Earlier pending statements historical.

## OPT-4.4d delivery — 2026-12-07
See docs/OPT4_4D_INTEGRATED_VALIDATION.md. Candidate 39eb4beff0bf786157d2f5e18bf57be1396dcf74, archive 97eb706cda01cfa53ec117fbe4b683acba3c7df8. Raw reuse on position-only seeks with LRU256, conservative invalidation; 71959 exact tested assertions per suite. Startup/held-tail diagnostics added, not proven fixes. Await I1–I6 including combined dense workload, repeated fresh Play, Lines/static Bokeh and AV1 EOF export, Source Preview RAM/reset. Qt/Windows Build unconfirmed; no claim real mixed endurance pass. Latest accepted rollback 7f2e997. OPT-4.5 and 4.6 still pending.

## OPT-4.4d validation result — 2026-12-07
See OPT4_4D_VALIDATION_2026-12-07.md. Runtime39eb4be I1 FAIL, I2–I6 user PASS, Build unconfirmed. Two attached-picture sources rejected metadata-video-count; 16-source proxy coverage vs23 video sources used, repeated resident reload; 592/1478 first-lookup misses. Raw seek refresh hit93.38%, no sustained audio resets across19 sink epochs, mixed run317.363s. Current four held frames explained by scheduled tail123ms beyond probed video end. Proposed OPT-4.4d.1 Proxy Coverage & Seek Recovery awaits authorization; keep accepted rollback7f2e997 and block OPT4.5. No runtime/ZIP changes. Prior pending statements historical.

## OPT-4.4d.1 delivery — 2026-12-07
See docs/OPT4_4D_1_PROXY_COVERAGE.md. Candidate 312e2e8ded99f3283e9fad6b7731f4bd898f7944, archive a46b6b81147bc4394cf74231c9c0f06acd46784b. Exact pure test blobs verified; 57576 checks PASS; local FFmpeg fixture 48 frames, identical366373B payload with/without attached image. Qt fixtures added but not run. Preserve disk budgets, exact PTS, worker and FFT. Synchronous index reload bounded by index size, not latency. Await R1–R5; no actual original-source or Windows build claim. OPT4.5 blocked pending I1.

## OPT-4.4d.1 acceptance — 2026-12-07
See OPT4_4D_1_ACCEPTANCE_2026-12-07.md. Runtime312e2e8 R1–R5 user PASS, both attached-picture originals verified, catalog27/27, 269/269 first cache hits and no user-seek loading paint. Three logical resets, 393.933s continuous audio,23 handoffs, no sustained reset or reported interruption. One110.442ms service gap with130ms queued; all accounting PASS. Residual effect/paint latency and Bars cost tracked, not functional blockers. OPT-4.4 integrated scope accepted, latest functional checkpoint312e2e8; Build unconfirmed, OPT-4.5 ready not started. No application/ZIP changes. Earlier pending statements historical.

## OPT-4.5 delivery — 2026-12-07
See docs/OPT4_5_LONG_PLAYBACK_EXPORT.md. Candidate 3276855d3b0ec2af12f41ef46b7be35c03873ecd, archive 46892a6b3323a0ccebf604b33493a9437fe38ba5. Exact tested gate/test blobs verified, 80011 checks PASS each suite; Qt file publication fixtures added but not executed. Keep 312e2e8 accepted baseline. Await L1–L6 incl >=30min continuous mixed Playback, long export, cancel new/existing target copies, retry, workspace and memory evidence, confirmed Release build. Prior history superseded only where explicitly stated. OPT-4.6 remains pending.

## OPT-4.6 — Diagnostics Lifecycle Cleanup — 2026-12-07
User authorized the targeted maintenance after OPT-4 functional acceptance at 3276855. L1–L6 user PASS on long Debug workload; Release regression F1–F4 confirmed, F5 functional PASS but six late heartbeats, F6 two startup closed-device reads. Long Debug playback/export (>35 min, 63380 frames); Release short retry and overwrite SHA-256 identical; no audible/visible interruption reported. Keep 3276855 as rollback. See OPT4_6_DIAGNOSTICS_LIFECYCLE.md for scope, changes and D1–D5 Release acceptance. Candidate requires build and runtime validation; OPT-5 not started.

## Pre-OPT5 — Multi-clip Delete & Ripple Delete
User confirmed Release 5c37be0 U1–U5 PASS including Undo/Redo, linked AV, track locks, Save/Open, playback and export. User requested group Delete/Ripple Delete. See docs/PRE_OPT5_MULTI_DELETE.md. New candidate requires M1–M4 Windows validation; OPT-5.1 not started.

## OPT-5.1 — Compositor Profiling & GPU Feasibility
Pre-OPT5b 804cfc8 accepted by user (Release M1–M4 PASS). See docs/OPT5_1_COMPOSITOR_FEASIBILITY.md. CPU cohort profiling and optional isolated synchronous D3D11 synthetic probe; production CPU output unchanged. Windows Release and P1–P4 validation pending. OPT-5.2 not started.

## OPT-5.2a — CPU Spectrum Bars Optimization & Visual Parity
OPT-5.1 ff466c5 functional acceptance, P3 Lines deferred; user approved OPT-5.2a. Reference default with opt-in exact layout/brush cache and bounded pixel preflight. See docs/OPT5_2A_CPU_BARS.md. No production GPU switch. Await A1–A4 Release validation.

## OPT-5.3a — Canvas Preparation & Copy Elimination
OPT-5.2a 2acd610 accepted functional/parity, no measurable gain; Reference Bars remains default. User approved fitted background candidate: exact 1:1 centered copies plus margin-only initialization, conservative fallback and actual FrameComposer pixel preflight. See docs/OPT5_3A_FITTED_BACKGROUND.md. Await C1–C4 Windows Release acceptance.

## OPT-5.3b — Frame Transport & Safe Copy Reduction
OPT-5.3a c06709a functional/benchmark parity accepted (Fitted opt-in, cancel only separately proven Reference). User approved safe disposable-frame candidate. See docs/OPT5_3B_SAFE_FRAME_REUSE.md. One complete successor required before in-place painting; pristine held/recovery frames, no threads/transport change. Reference default. Await T1–T4 Release validation.

## OPT-5.3 Final — Canvas & Transport Consolidation
OPT-5.3b e4af1bf accepted functional, 2369 disposable frames and exact output SHA, combined cancel/overwrite PASS; Work A/B neutral, manual A/B 137.94s Reference vs 132.95s Disposable (3.62% less; 3.17% incl preflights). User approved promotion of Fitted only; Reference Bars and transport defaults, Disposable optional, GPU probe off. Shared route policy preserves pixel-preflight gates and isolates diagnostic/experimental routes. See docs/OPT5_3_FINAL_CONSOLIDATION.md. Await short F1–F4 Windows Release confirmation; OPT-5.4 not started. Earlier pending OPT-5.3a/b statements are historical.

## OPT-5.3 Final-P1 — Proxy Portrait Orientation Support
Final 9e877c5 functional acceptance in tested scope, QSV repeat long135.22s and short24.022s Reference vs22.637s Fitted, short SHA parity, F2 hash inconsistency requires recompute only. Reproduced source5be4ca3a job64 exact -90 matrix/SAR missing; no Final regression. Quarter-turn eligibility and explicit transpose before existing scale, cache contract unchanged. Virtual Test Lab:310023 checks in each C++ suite,7/7 FFmpeg exact packs/PTS,640 native index lookups. See docs/OPT5_3_FINAL_P1_PROXY_PORTRAIT.md. Await Windows P1–P3; OPT-5.4 not started. Earlier pending Final notes historical.

## OPT-5.4a — Bokeh Motion & Clip Culling
P1 7b504f3 user RUNTIME PASS P1–P3;2454 frames and454/454 proxy lookups,5/5 cache reuse. Missing Final QSV file deleted, CPU hash confirmed; QSV hash not reverified, user approved progression. New Bokeh candidate opt-in with unchanged Reference, one bounded prepared motion cache and guarded clip culling. Local LAB PASS exact motion 3,643,002 particles per compiler suite, GCC9654583/Clang9642219 checks; paired math-only benchmarks 15–16% reduction stable nonzero twinkle, 55.8% zero twinkle, negligible animated change. Logical outside ~23%, actual Qt raster and Windows unverified. See docs/OPT5_4A_BOKEH_PREPARED.md. Await B1 paired parity and performance; no default promotion or further composite changes. Prior pending P1 notes historical.

## OPT-5.4b — Composite & Transport Bottleneck Analysis
OPT-5.4a 291ce79 functional and SHA parity PASS, performance benefit not demonstrated; Reference Bokeh remains default. Current reports isolate frame input and encoder send as ~58–69% of main frame work. Actual Linux FFmpeg native transport lab26 runs/2400 frames, exact raw and MP4 parity within each fixture length; 1MiB request Encoder TCP 4/5 wins, median paired wall -4.046%, one +9.569% regression, no Qt/QSV proof. See docs/OPT5_4B_TRANSPORT_ANALYSIS.md and results CSV. Analysis/test-only checkpoint; application runtime remains291ce79, no overlay or user benchmark needed. Keep accepted routes. Further encoder transport work must first qualify actual Qt bounded writer, fault/cancel/peer safety and measured target benefit; otherwise proceed to OPT-5 Final. Prior pending OPT-5.4a statements historical.

## OPT-5.4c — Qualification complete / OPT-5.4 closure
CI source1fd8c0f, run50482144959, actual Windows and Ubuntu Qt6.8.3 Release4/4 each after Windows controlled-sink ReadFile correction. Both12129 policy checks, nine fault cases/OS, retry and all A/B parity PASS. Two CI sessions FFmpeg Windows median paired wall -1.46376% then +0.276437%, send -17.0244% then +10.9685%; Ubuntu wall -6.8937% then -9.3786%. See docs/OPT5_4C_QT_TRANSPORT_QUALIFICATION.md and logged pair CSV. Isolated CI PASS, Windows performance qualification not met; no production TCP integration. OPT-5.4 closed, retain QProcess stdin and Reference Bokeh; runtime291ce79 unchanged. Next OPT-5 Final integrated validation and consolidation, not yet implemented. No user ZIP or benchmark required for closure. Prior pending OPT-5.4 notes historical.

## OPT-5 Final — Integrated validation started
User approved Final. Keep accepted app runtime291ce79 and closure41d9c15, no new optimization or production TCP. Branch-specific Windows/Linux Qt6.8.3 full Release build, complete project regression and actual worker FFmpeg integration (126 frames, six held, all modes, Fitted/Reference exact MP4, active cancellation/new+overwrite, retry, guard and cleanup). See docs/OPT5_FINAL_INTEGRATED_VALIDATION.md. Initial gate CI pending, no application changes or overlay. Do not claim final acceptance or QSV/GUI hardware coverage from hosted tests.

## OPT-5 Final-B — Bokeh fallback qualification
0136b8d / CI50486773134: both full builds and actual export worker integration PASS; Ubuntu43/43 project, Windows42/43 project (one Bokeh synthetic fallback assertion). Windows workspace retry3 successful, Ripple keyboard PASS both. Three exact 126-frame/6-held exports, active cancel/new+overwrite, retry, guards and cleanup per OS PASS. Remaining case10 CompositionMode_Source invokes unchanged Reference. Strict independent-canvas comparisons stay mandatory for nine optimized cases; three fallback cases now additionally require exact same-storage Reference replay with preserved initial bytes and same sprite, log reference cross-canvas differences, data-driven sizes and comparator negative test. See integrated validation doc. Bokeh remains Reference default. New candidate CI pending, no overlay until full gates pass.
