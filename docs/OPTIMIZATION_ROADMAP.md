# WaveformStudio optimization roadmap and working agreement

Confirmed by the user on 2026-11-29. The five OPT phases below are the
user-supplied roadmap, not a reconstruction of the earlier Phase 6F work.
Repository: Huytrhg/WaveformStudio
Development branch: feature/b4.3.3-gaussian-glow-filled

## Roadmap

| Phase | Agreed name | Agreed scope | Current status |
|---|---|---|---|
| OPT-1 | Core Performance & Profiling | Optimize FFT, clip lookup and Export; add performance statistics. | Accepted as the working baseline for the reported tests; hotfix published. |
| OPT-2 | Preview / Export Consistency | Align effects, colors, animation and audio response. | In progress: CPU fallback seek validated on 716c46e; user reports Loading fixed on b9c75a1 (2026-11-30). Four functional checks largely OK per user; Hybrid GPU ~20 HUD paint FPS and slight stutter; CPU fallback also slightly stutters (FPS unavailable). Diagnostics received: 18.9 rolling paint FPS, 30fps PTS, conversion/paint bottlenecks; paint optimization tested: Hybrid GPU 23.5 FPS, CPU fallback 30.2 FPS; native ACTIVE, no GPU errors. NV12 changes excluded at user request; lightweight HUD tested: Hybrid GPU 27.8 rolling paint FPS, 8.376ms mean paint, zero GPU errors; final visual/smoothness acceptance pending. OPT-2.1b remains pending. |
| OPT-3 | GPU Export Acceleration | Accelerate compositing, reduce CPU/GPU transfers, leverage Intel Quick Sync. | Planned, after OPT-2. |
| OPT-4 | Long Project Optimization | Manage cache, RAM, Timeline and Audio for long projects. | Planned. |
| OPT-5 | Stability & Release | Stress testing, error handling, project recovery and release preparation. | Planned. |

Do not rename the phases or replace OPT-2 with a speed-only optimization pass.
OPT-1 acceptance is not a claim that all media, effect combinations or long
projects have passed release qualification. See OPT1_ACCEPTANCE_2026-11-29.md.

## Agreed delivery workflow

1. Fetch the current development branch and inspect its head before each change.
   Use that source as the base; do not overwrite newer work with old attachments.
2. Develop a scoped feature/update. Record the base commit, files touched and
   checks actually performed. Keep unrelated behavior unchanged.
3. Publish the changes to the same GitHub branch. Check for concurrent branch
   updates and preserve existing history; do not force-push unrelated changes.
4. Provide the user with only changed/new runtime/build files needed to run
   the app in an overlay ZIP with repository-relative paths and commit SHA.
   Tests, documentation, instructions and logs stay on GitHub, not in the ZIP.
   Verify overlay file identities against the development commit. A separate
   GitHub delivery-only snapshot may generate the ZIP when local transfer is
   blocked; never merge that tree into the development branch.
5. State exactly which Windows build/runtime, visual or performance results are
   needed. The user updates their computer, runs those tests and reports results.
6. Record those results, distinguish user validation from assistant-run tests,
   and accept, revise or roll back the scoped update before advancing.

Do not claim to have compiled/run Windows or tested Intel QSV without doing so.
Do not change the native Preview presentation pipeline as an incidental export
optimization. The current branch, including later feature work, is authoritative;
old Phase 6F snapshots must not replace it blindly.

## Current checkpoint

- Original OPT-1 source: 1b6ccf1b1bb37b60346335de52263823c7622dbf.
- User-tested raw-video transport hotfix: fb9ed0131afaeeb5756cbb5fe1c4d84d52f5a74f.
- All nine files from WaveformStudio-b4.3.3-cpu-h264-hotfix.zip were imported
  unchanged. Their Git blob hashes match the archive contents.
- The original HOTFIX_CPU_H264.md and TEST_RESULTS_CPU_H264.txt remain historical
  package records. Their creation-time statements are superseded by the dated
  acceptance record and the published hotfix commit, not silently rewritten.
- OPT-2 begins from this hotfix, not from the pre-hotfix exporter.

## OPT-2 implementation checkpoint

- OPT-2.1a has progressed through seek diagnostics and actual SpectrumDisplay
  image-commit readiness at 716c46e. The user confirmed CPU fallback works
  without persistent Loading, while Hybrid GPU still had the symptom.
- Runtime checkpoint b9c75a1 addresses native DXGI visibility and current-frame
  GPU readback for paused Timeline preview. The user reported on 2026-11-30
  that Loading was fixed. See OPT2_1A_GPU_STILL_PRESENTATION.md.
- Start any continuation in a new conversation with CHAT_HANDOFF.md. Keep it
  up to date with commits, Windows evidence, and next steps.
- OPT-2.1a Loading fix has positive Windows user feedback. User reports the
  four final checklist items largely OK, except apparent low FPS/slight
  stutter. Preserve b9c75a1 runtime; assess native presentation path and
  playback cadence with existing Diagnostics before closure. A/B follow-up:
  Hybrid GPU about 20 HUD paint FPS; CPU fallback FPS obscured, both modes
  slightly stutter. No pre-patch baseline or unique-frame/display FPS
  measurement, so a numerical regression is not established. OPT-1
  acceptance is unchanged.
- See OPT2_1A_PREVIEW_CADENCE_REVIEW_2026-11-30.md for the measured baseline.
  OPT2_1A_PREVIEW_PAINT_OPTIMIZATION.md documents the implemented candidate
  (mainwindow.cpp only), static checks and Windows test. Preserve b9c75a1
  as the Loading-fix rollback boundary. User Diagnostics on 2584cc1 confirms
  improved reported paint rate and intended GPU/CPU routes. See
  OPT2_1A_PREVIEW_PAINT_RESULTS_2026-11-30.md. Do not repeat NV12 conversion
  experiments (explicit user rejection after worse prior results). User-approved
  follow-up implemented: lightweight HUD summary in both paint paths;
  full Diagnostics retained unchanged. See OPT2_1A_HUD_SUMMARY.md.
  Windows user report on dc0d8b0: 27.8 rolling paint FPS (vs 23.5 and
  18.9), mean paint 8.376ms, 2359/2391 native GPU frames, errors 0.
  See OPT2_1A_HUD_RESULTS_2026-11-30.md. Snapshots differ in duration and
  include idle gaps; no controlled sustained FPS or causal gain claim.
  Recommend closure after brief user confirmation of visual smoothness
  and paused seek, without further FPS modifications.
- Shared Spectrum timing/smoothing, per-clip state, Peak Hold and remaining
  visual consistency work are not completed by this seek-only patch.
