# WaveformStudio optimization roadmap and working agreement

Confirmed by the user on 2026-11-29. The five OPT phases below are the
user-supplied roadmap, not a reconstruction of the earlier Phase 6F work.
Repository: Huytrhg/WaveformStudio
Development branch: feature/b4.3.3-gaussian-glow-filled

## Roadmap

| Phase | Agreed name | Agreed scope | Current status |
|---|---|---|---|
| OPT-1 | Core Performance & Profiling | Optimize FFT, clip lookup and Export; add performance statistics. | Accepted as the working baseline for the reported tests; hotfix published. |
| OPT-2 | Preview / Export Consistency | Align effects, colors, animation and audio response. | Accepted in agreed scope: OPT-2.1a accepted by user 2026-11-30 at runtime dc0d8b0 (Loading fixed, smoother Preview; Hybrid 27.8 rolling paint FPS, no GPU errors). OPT-2.1b accepted by user 2026-11-30 at 2854e77 (shared Spectrum state, Sensitivity and full six-item checklist). Shared Overlay Timing & Response accepted by user 2026-11-30 at 6b067bf (all six checklist items). Visual Consistency shared Bars/Particles shapes and Qt emit hotfix accepted by user 2026-11-30 at a1acc6e; both renderers visible and all six visual checklist items OK. Edge Glow & Bokeh Visual Consistency accepted by user 2026-11-30 at bd6a760 (all six checklist items); Filled & Lines Glow Optimization accepted by user 2026-11-30 at 69c4a3f (all seven checklist items); Timeline overlap handoff and thin clip borders accepted at 0ff628e (7/7, brief boundary Loading remains); brief boundary hold candidate 3d4f391 failed reported transition tests; Running Handoff Clock Recovery accepted by user 2026-11-30 at fc7ebe8 (all six items, including always-on Snap; no persistent Loading in reported cases, not gapless); Keyframes, Animation & A/V Consistency user-confirmed OK; OPT-2.3 Instant Seek & Seamless Playback approved, first candidate c8c42dd insufficient UX improvement; active image preload 032ada6 also insufficient; indexed proxy 2acfefe Seek/scrub user-confirmed very smooth after ready; OPT-2.3b Dual Decoder Promotion and Standby Stabilization ACCEPTED 2026-12-01 at 9d7c586 (3/3 targeted retests, including large overlap); OPT-2.3c diagnostics d63ab64 measured continuous audio epoch through five cuts; post-promotion software clock offset up to 184ms; Boundary Clock Compensation 375d84f one effective measured rate pulse; one reused standby fallback; Standby Decoder Recovery 84828b4 measured 14/15 promotions in three runs, one fresh retry also failed at adjacent frame; OPT-2.3c ACCEPTED 2026-12-01 at 47f8466: three full runs, 15/15 promotions and 18/18 interior cuts without fallback or boundary audio reset, five successful compensation pulses, user confirms smooth video/audio; direct detour return not independently successful, fresh recovery succeeded. Automatic Proxy Preparation & Status ACCEPTED 2026-12-02 at 0dfcfb1 (8/8, actual q5->9->15 recovery and successful project lifecycle retest); OPT-2.3d ACCEPTED at d1e8163; P1-P6 user PASS with earlier Lines reservation now resolved. OPT-2 ACCEPTED at d43190b on 2026-12-02 (R1-R5 PASS); Workspace Interaction Polish ACCEPTED at 85ef2c5 (U1-U5 PASS); Timeline Selection & Ripple Delete ACCEPTED at 21fdc73 (T1-T4 PASS, 2026-12-02); latest accepted baseline 21fdc73; OPT-3 ready to begin when requested, not started. NV12 conversion unchanged. |
| OPT-3 | GPU Export Acceleration | Accelerate compositing, reduce CPU/GPU transfers, leverage Intel Quick Sync. | Completed working phase; OPT-4 descends from release checkpoint ce50d59. Historical OPT-3 benchmark details are not reconstructed here. |
| OPT-4 | Long Project Optimization | Manage cache, RAM, Timeline and Audio for long projects. | Active; full prior accepted rollback 10b0b63; Effect Controls K1–K5 PASS at 5fafedd; OPT-4.3b / P6 accepted in reported functional scope at 7169a6d; larger workload remains unmeasured. OPT-4.4a functionally accepted at 4dae42e on 2026-12-06 (A1–A5 user PASS; Build not separately confirmed). Supplemental endurance test validates live PCM LRU but reveals 27 sustained audio clock resets. User confirmed foreground audible interruption and authorized OPT-4.4a.1. Candidate 13e005a retested; D1 FAIL (3–4 audible interruptions, 1 sustained reset over 31m18s); three step-like audio clock losses coincide with increased pump-gap counters. User confirmed the three audible interruption times and authorized OPT-4.4a.2. Dedicated audio service c0e7efe functionally accepted (E1–E5 user PASS, Build not separately confirmed); 30m58s continuous audio playback with six >400ms GUI gaps, zero audible interruptions and drift resets. OPT-4.4b waveform functionally accepted at 16ab234 on 2026-12-07, W1–W5 user PASS; Build not confirmed. Waveform scan and paint measured; one first-Play startup audio drift reset remains an open regression check, not a recurrence of demonstrated long-run GUI starvation. OPT-4.4c functionally accepted at 7f2e997 on 2026-12-07 (C1–C5 user PASS, Build not confirmed). Demand-driven export measured 855 FFT calls at both 30/60fps; 263.677s mixed playback with zero drift resets. Repeated seek warm-up and Spectrum Bars rendering are measured remaining costs; cold-start latency observed without reset. OPT-4.4d runtime 39eb4be tested 2026-12-07: I1 FAIL (Seek/Scrub Loading), I2-I6 user PASS, Build not separately confirmed. Confirmed attached-picture metadata rejection (two IDs), 16-source resident proxy coverage limit vs 23 video sources used in export, repeated resident reloads, 93.38% raw-analysis hit ratio on measured seek refreshes, 317.363s mixed playback and no audio drift reset. I1 was initially failed. OPT-4.4d.1 312e2e8 retest on 2026-12-07: user R1–R5 PASS, 27/27 Ready including both attached-picture originals, 269/269 first cache hits, no user-observed seek loading or audio interruption, 393.933s continuous sink run and 23 handoffs. Integrated OPT-4.4 accepted in tested functional scope; Build remains unconfirmed. Remaining seek effect/paint latency and one service gap tracked without declaring functional failure. User authorized OPT-4.5; candidate 3276855 delivered with atomic Cancel/Commit gate, export progress/cleanup diagnostics, save-space preflight and playback run fields. 80011 standalone checks PASS; Windows endurance and long export/cancel/retry acceptance pending. See current checkpoint below. |
| OPT-5 | Stability & Release | Stress testing, error handling, project recovery and release preparation. | Planned. |

Do not rename the phases or replace OPT-2 with a speed-only optimization pass.
OPT-1 acceptance is not a claim that all media, effect combinations or long
projects have passed release qualification. See OPT1_ACCEPTANCE_2026-11-29.md.

## Current roadmap checkpoint — 2026-12-04 (Asia/Ho_Chi_Minh)

The user supplied the original adjusted OPT-4 roadmap screenshot on 2026-12-04
and confirmed they will update/test the OPT-4.3b candidate. This restores
the agreed sequence; the candidate's paint/viewport work is a subset of the
agreed many-clips-and-keyframes scope. Do not advance to OPT-4.4 before
OPT-4.3b is accepted.

Latest accepted runtime/rollback: `10b0b63` (Build and F1–F4 PASS, user report).
Latest functionally accepted runtime: `312e2e8` (OPT-4.4d.1 R1–R5 user PASS 2026-12-07; I1 retest closes integrated OPT-4.4 functional scope; Build not separately confirmed). Previous fully accepted rollback `7f2e997` (OPT-4.4c); `39eb4be` retains historical I1 FAIL despite I2–I6 PASS. Previous functional rollback `16ab234` (OPT-4.4b W1–W5 PASS; isolated startup drift reset tracked; no reset in 7f2e997 trace). Previous functional/endurance checkpoint `c0e7efe` (OPT-4.4a.2 E1–E5 PASS). Earlier PCM checkpoint `4dae42e` (A1–A5 PASS but long-playback drift); `13e005a` diagnostic candidate failed D1 and is not an endurance-accepted rollback. Earlier accepted functional rollback: `7169a6d` (OPT-4.3b.2a H1–H4 PASS). Retain `5fafedd` as earlier UI checkpoint and `10b0b63` as prior fully accepted rollback. P6 user PASS on 2026-12-04; new profile covers only 8 clips/12 keyframes. Functional OPT-4.3b closed; carry representative load and endurance validation into OPT-4.5/4.6 before final acceptance.
Full-source candidate branch: `delivery/opt4.5-endurance`.
Current test candidate: `3276855` (OPT-4.5); five-file ZIP over `312e2e8`: https://github.com/Huytrhg/WaveformStudio/archive/46892a6b3323a0ccebf604b33493a9437fe38ba5.zip
Accepted functional runtime: `312e2e8` (OPT-4.4d.1); nine-file ZIP over `39eb4be`: https://github.com/Huytrhg/WaveformStudio/archive/a46b6b81147bc4394cf74231c9c0f06acd46784b.zip
Prerequisite OPT-4.4d seven-file ZIP over `7f2e997`: https://github.com/Huytrhg/WaveformStudio/archive/97eb706cda01cfa53ec117fbe4b683acba3c7df8.zip
Accepted functional runtime: `7f2e997` (OPT-4.4c); nine-file ZIP over `16ab234`: https://github.com/Huytrhg/WaveformStudio/archive/76377ec0a674092ef83e0b5a2befcc338fa5281e.zip
Accepted functional runtime: `16ab234` (OPT-4.4b); six-file ZIP over `c0e7efe`: https://github.com/Huytrhg/WaveformStudio/archive/edca2663cb8328072cf99c9cd79b30094899ac8e.zip
Accepted functional runtime: `c0e7efe` (OPT-4.4a.2); six-file ZIP over `13e005a`: https://github.com/Huytrhg/WaveformStudio/archive/66001b2c0789a53bbc36cb1b3637a79e40671382.zip
Prerequisite five-file ZIP (13e005a over 4dae42e): https://github.com/Huytrhg/WaveformStudio/archive/eac4a9b0a7f4b0d5d68077bd75cd2d043a52a5ae.zip
Accepted functional runtime: `4dae42e` (OPT-4.4a); application-build-only ZIP: https://github.com/Huytrhg/WaveformStudio/archive/7d4ad2ad6732aed130a2301de6c277e3b0abbc0c.zip (four files over `7169a6d`).
Latest application-build-only ZIP: https://github.com/Huytrhg/WaveformStudio/archive/acf3e89e4fa531049872a20c1aff82615565972c.zip (eight files over `5fafedd`).
New application-build-only ZIP: https://github.com/Huytrhg/WaveformStudio/archive/8035d4b3232d661b8de28c0bce404002ddf9840c.zip
(apply over `63368b6`; six runtime files only).
Earlier prerequisite ZIP: https://github.com/Huytrhg/WaveformStudio/archive/3bfd09df8b32ec42efe7593ac8a0783bf2ee103c.zip
(apply over `10b0b63`; never merge archive-only tree).

| Step | Scope | Status / priority |
|---|---|---|
| OPT-4.1 | Resource Profiling | Data collected / accepted (`fa11663`) |
| OPT-4.2a | Project Resource Lifecycle & Preview Reset | Accepted (`b7f127c`) |
| OPT-4.2b | Proxy Compatibility & Idle Preparation | Accepted via scoped follow-ups |
| OPT-4.2b.2 | Rotation Compatibility & Idle Retry | Accepted (`e5fdf4d`) |
| OPT-4.2b.3 | Proxy Timestamp Compatibility | Accepted (`8cb6607`) |
| OPT-4.2b.4 | Proxy Budget & Cache Retention | Accepted (`d6abe48`) |
| OPT-4.3a | Fit Timeline & Follow Playhead | Accepted with recovery follow-up |
| OPT-4.3a.1 | Follow Playhead Recovery | Build + F1–F4 PASS (`10b0b63`) |
| OPT-4.3b | Timeline with many clips and keyframes | Functionally accepted at `7169a6d` (P1–P5 and P6 user PASS, H1–H4 PASS); representative dense workload not measured |
| OPT-4.3b.1 | Effect Controls / Keyframe Panel Refresh | Functional PASS `5fafedd` (K1–K5); Build not confirmed |
| OPT-4.3b.2 | Many Clips & Keyframes Validation | P6 user PASS at `7169a6d`; profile on 8 clips/12 keys, no dense-workload performance claim |
| OPT-4.3b.2a | Keyframe Timing Preservation | Functionally accepted `7169a6d`, H1–H4 user PASS 2026-12-04; Build not separately confirmed |
| OPT-4.4 | Audio, Waveform and FFT | Active; OPT-4.4a functionally accepted at `4dae42e` |
| OPT-4.4a | Audio Cache & PCM Read-ahead | Functionally accepted `4dae42e`; A1–A5 user PASS; Build not confirmed; live LRU PASS in supplemental test; sustained audio drift remains open |
| OPT-4.4a.1 | Long Playback Audio Clock Diagnostics & Recovery | Candidate `13e005a`; D1 FAIL; diagnostic telemetry and PCM bounds verified; D2–D4 not explicitly confirmed; Build not confirmed |
| OPT-4.4a.2 | Dedicated Audio Playback Service | Functionally accepted `c0e7efe`; E1–E5 PASS; 30m58s continuous audio-only run; no audible interruption, zero drift resets; Build not confirmed |
| OPT-4.4b | Waveform Optimization | Functionally accepted `16ab234`; W1–W5 user PASS; 75min scan 2.372s, mean paint 2.895ms; Build unconfirmed, startup audio drift check open |
| OPT-4.4c | FFT & Audio Analysis | Functionally accepted `7f2e997`; C1–C5 user PASS; 855 FFT windows for both 855 and 1709 output frames; zero drift resets in trace; Build unconfirmed |
| OPT-4.4d | Integrated Validation | Functionally accepted after I1 retest at `312e2e8`; historical `39eb4be` I1 FAIL preserved; I2–I6 user PASS; Build unconfirmed |
| OPT-4.4d.1 | Proxy Coverage & Seek Recovery | Functionally accepted `312e2e8`; R1–R5 user PASS, 27/27 Ready, 269/269 first cache hits, exact PTS checks and no seek Loading paints; Build unconfirmed |
| OPT-4.5 | Long Playback & Export | Candidate `3276855`; cancellation gate and endurance diagnostics; 80011 standalone checks PASS; Windows L1–L6 pending |
| OPT-4.6 | Regression & Final Acceptance | Last step of OPT-4 |

Acceptance at `10b0b63` follows the user-reported Windows results. The supplied
Follow trace contains manual-scroll suspension, idle-timeout recovery, follow
scrolling after zoom/fit, and clip boundary playback; no new independent Windows
build or universal performance claim. Preserve prior accepted behavior.

P1–P5 for 63368b6 were reported working; P4 profiling confirmed culling
on 19 clips with no keyframes. User approved OPT-4.3b.1 Effect Controls /
Keyframe Panel Refresh before P6. User reports K1–K5 PASS on 5fafedd; Build not confirmed;
OPT-4.3b.2 is the remaining many-clips/keyframes validation, not a new
optimization phase. The agreed OPT-4.4–4.6 and OPT-5 sequence is unchanged.

For OPT-4.3b, retain P1–P5 evidence and additionally exercise a
representative many-clip, dense-keyframe timeline: paint/seek/zoom, edits and
Undo/Redo, Save/Open, and animation parity in Preview/Export. Record actual
clip/keyframe counts and WFS-OPT4.1 timeline.paint counters; do not infer FPS
from synthetic candidate counts. Only implement additional keyframe changes
if evidence warrants them. OPT-4.4–4.6 retain their original titles; detailed
scope and acceptance criteria will be established before implementing each.

## OPT-5 — Stability & Release

Original agreed scope (2026-11-29): stress testing, error handling, project
recovery and release preparation. Begin only after OPT-4.6 acceptance.
The following subdivisions are a **proposed working outline**, not previously
agreed substeps or authorization to implement new features:

| Proposed step | Scope |
|---|---|
| OPT-5.1 | Stress & endurance testing: long sessions, repeated project open/close, playback/export/cancel, resource growth |
| OPT-5.2 | Error handling: missing or unsupported media, disk/write failures, decoder/encoder failures, safe cancellation and fallback |
| OPT-5.3 | Project recovery & data integrity: review Save/Open, interrupted saves and recovery behavior; propose scoped fixes only as needed |
| OPT-5.4 | Release preparation: Release build, Windows deployment/dependencies, versioning and clean-machine smoke tests |
| OPT-5.5 | Final release acceptance: regression checklist, documented limitations and frozen release/rollback baseline |

Detailed OPT-5 priorities, release packaging choices and acceptance criteria
remain to be confirmed after OPT-4; no release readiness or new recovery
feature is implied.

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

- OPT-2.1a ACCEPTED by user on 2026-11-30. Stable runtime:
  dc0d8b00ca25cd06aaa8a6a5e5ddeed74faab35d. See
  OPT2_1A_ACCEPTANCE_2026-11-30.md. User confirms smoother Preview and
  no persistent Loading. Earlier four-item functional checks largely OK.
- Milestones: 716c46e committed-image gate, b9c75a1 GPU still-frame
  presentation Loading fix, 2584cc1 Preview Paint optimization, dc0d8b0
  lightweight HUD. User snapshots: Hybrid rolling paint FPS 18.9,
  23.5, 27.8; mean paint 12.262, 9.537, 8.376ms. CPU fallback 30.2 FPS
  at 2584cc1; final GPU report 2359/2391 native frames, zero errors.
  These are observational paint metrics, not controlled sustained
  display FPS. OPT-1 acceptance is unchanged.
- Preserve the accepted runtime, especially native GPU presentation,
  paused current-frame readback, image-commit seek gate, paint/HUD
  optimization and the OPT-1 TCP export hotfix. User rejected NV12
  conversion experiments. No additional FPS work needed for acceptance.
- OPT-2.1b ACCEPTED by user on 2026-11-30. Accepted runtime:
  2854e7753bf4aeac17a8f9c96f52b40b90d5bc4e. See OPT2_1B_ACCEPTANCE_2026-11-30.md.
  Shared project-time 30Hz FFT sampling, independent per-clip response/
  Peak Hold, bounded seek warm-up and Spectrum Sensitivity (0..100,
  neutral 50, response speed rather than amplitude). User confirmed
  initial Bars comparison at a506d35, then all six final checklist
  items on 2854e77, including legacy default, slider, persistence, QSV
  comparison, Peak Hold/mode/layer checks, and smooth Preview without
  Loading. Historical pure C++ state (25,441) and sensitivity (47,855)
  checks pass Release and ASan/UBSan; Qt integration tests not run by
  assistant. No new performance numbers or exhaustive parity claim.
- Shared Overlay Timing & Response ACCEPTED by user on 2026-11-30
  at runtime 6b067bfaa75b0dc977781bfbc95cfaf63c485e5b. See
  OPT2_SHARED_OVERLAY_ACCEPTANCE_2026-11-30.md and OPT2_SHARED_OVERLAY_TIMING.md.
  Common 30Hz per-clip response for AudioZoom, AudioShake,
  ExposurePulse, Glow, Bokeh, RainGlass and Particles; clip-local
  movement clocks, bounded seek warm-up, shared FFT cache. Timeline
  still Bokeh uses existing Qt sprite to avoid stale GPU readback;
  normal GPU playback unchanged. User confirms all six final checklist
  items, including Audio Reactive, pause/seek/resume, clip boundaries
  and some keyframes, QSV comparison, Sensitivity, smooth Preview and
  no Loading. Historical 26,812 pure C++ checks PASS optimized and
  ASan/UBSan; Qt integration tests not run by assistant. No new FPS,
  export-time or pixel-difference measurements. Preserve 6b067bf
  as latest accepted runtime rollback boundary; 2854e77 remains the
  earlier accepted Spectrum checkpoint. This update is docs-only.
- Visual Consistency shared Spectrum shapes ACCEPTED by user on
  2026-11-30 at a1acc6e2a54e878e8a327c93f9f388037e71cfaa. See
  OPT2_VISUAL_SHAPES_ACCEPTANCE_2026-11-30.md and OPT2_VISUAL_SPECTRUM_SHAPES.md. User asks for
  realistic Dancing Particles Preview without excessive resource cost.
  Shared Bars/Particles shape and color generation with 1080p reference
  Timeline units, one analytic GPU quad per round shape, normalized
  size/Glow/peak geometry, black letterbox and fitted Edge Glow clip.
  Existing 1080p CPU geometry used as reference; 720p/4K fixed-pixel
  details intentionally scale. 2,596,633 standalone geometry checks
  pass optimized and ASan/UBSan; Qt adapter and HLSL tests not run by
  assistant. Initial cf11cb3 Bars/Dancing Particles invisible because
  Qt empty emit macro erased shape callbacks. Reproduced FAIL 16,
  renamed callbacks only, reran 2,596,633 geometry checks with Qt-like
  macro optimized and ASan/UBSan PASS. See OPT2_VISUAL_SHAPES_QT_EMIT_FIX.md.
  User confirms both modes restored in Hybrid GPU and CPU fallback,
  and all six Visual Consistency checklist items OK, including QSV
  comparison and smooth seek/Loading behavior. No new numeric FPS,
  native-path counters or pixel-difference measurements. Latest accepted
  runtime a1acc6e; retain 6b067bf as earlier checkpoint. Docs-only update.
- Edge Glow & Bokeh Visual Consistency ACCEPTED by user on 2026-11-30
  at bd6a76047a235079d04295774db9224122640ec7. See
  OPT2_EDGE_GLOW_BOKEH_ACCEPTANCE_2026-11-30.md and OPT2_VISUAL_EDGE_GLOW_BOKEH.md.
  Shared original Qt 512x512 Glow texture (all stops, feather,
  opacity, rotation), cached GPU upload and existing screen blend.
  Timeline Bokeh shared cached 128x128 sprite and scene for all shapes,
  replacing circular async readback including Play; Source circular
  GPU route preserved. User confirms all six checklist items including
  near-100 Bokeh count/smoothness, renderer/QSV comparison, combined
  Spectrum/Glow/Bokeh and paused seek/Loading. Historical 1,056,029
  standalone visual math assertions PASS optimized and ASan/UBSan
  with Qt-like macros. Qt tests added but not run by assistant; no
  independent Windows/HLSL run, new numeric FPS/utilization, upload
  counts or pixel comparison. Dense Bokeh CPU sprite and animated Glow
  texture rebuild costs remain unquantified. Latest accepted rollback
  runtime bd6a760; a1acc6e earlier accepted checkpoint. Docs-only update.
- Filled & Lines Glow Optimization ACCEPTED by user on 2026-11-30 at
  69c4a3f09f1718b5e5daa5bb9c1f4c5081613e45. See
  OPT2_FILLED_LINES_GLOW_ACCEPTANCE_2026-11-30.md. Shared exact sliding-window
  soft blur, reusable thread-local buffers and corrected Glow strength.
  All seven final Windows checklist items PASS by user report, including
  smooth Filled at Glow 3%, Lines, QSV and Pause/Seek/Resume. No new numeric
  performance or pixel measurements. Latest accepted runtime 69c4a3f;
  bd6a760 remains earlier accepted Edge Glow/Bokeh checkpoint.
- Running Handoff Clock Recovery ACCEPTED by user on 2026-11-30 at
  fc7ebe863180fb0f2db87015a3598084a8870456. See
  OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY_ACCEPTANCE_2026-11-30.md. All six final Windows checklist items passed, including
  both cold runs, warm playback, boundary Pause/Seek/Resume and always-on
  Snap. Earlier 3d4f391 transition candidate remains rejected. Latest
  accepted runtime fc7ebe8, prior overlap/thin-border checkpoint 0ff628e.
  No new numeric transition or A/V measurements or gapless claim.
- Keyframes, Animation & A/V Consistency user-confirmed OK on 2026-11-30;
  see OPT2_KEYFRAMES_AV_ACCEPTANCE_2026-11-30.md. No new quantitative measurements.
- OPT-2.3 Instant Seek & Seamless Timeline Playback approved. See
  OPT2_3_INSTANT_SEEK_SEAMLESS_PLAYBACK.md. 2.3a c8c42dd not accepted;
  active image preload 032ada6 also insufficient. Indexed Preview proxy
  and persistent standby 2acfefe confirmed very smooth Seek/scrub after
  ready. OPT-2.3b Dual Decoder Promotion / Standby Stabilization accepted
  at 9d7c586 on 2026-12-01 (all three targeted retests passed). See
  OPT2_DUAL_DECODER_PROMOTION_ACCEPTANCE_2026-12-01.md.
  Earlier accepted rollback 9d7c586; fc7ebe8 retained.
  OPT-2.3c ACCEPTED at 47f8466bce01e963e3ed8b9729582a4067692ddb on 2026-12-01.
  See OPT2_3C_CONTINUOUS_TIMELINE_AV_CLOCK_ACCEPTANCE_2026-12-01.md. Three full runs, 15/15 promotions, 18/18
  interior cuts without fallback/audio reset. Five compensation pulses
  restore 1x; one outward detour verified, return not stabilized directly,
  fresh recovery succeeds. User confirms smooth transitions. Latest
  accepted rollback 47f8466. Independent clock not implemented.
  Automatic Proxy Preparation & Status ACCEPTED at 0dfcfb1; latest rollback.
  OPT-2.3d Final Validation authorized, see OPT2_3D_FINAL_VALIDATION.md.
- Remaining OPT-2: audit other Qt Spectrum fixed-pixel details as
  warranted (Lines/Circular/Filled), OPT-2.3 and final end-to-end
  CPU medium/veryfast/QSV, Cancel, bounded transport, validation and
  safe-saving exit criteria. Reuse existing accepted evidence; target
  remaining gaps rather than repeat completed benchmarks. No forced
  CPU Spectrum fallback, full-resolution Preview or NV12 changes.
  Do not mark OPT-2 complete or advance to OPT-3 until user acceptance.
- Read CHAT_HANDOFF.md when continuing in a new chat; update it with
  current commits, Windows evidence and next steps.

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


## OPT-4.3b.2a functional acceptance — 2026-12-04
User reports "Đã đạt" in response to H1–H4 checklist on runtime 7169a6d26cf31b5c2f74b86c8952f586151f2e8a, interpreted as functional PASS for the four groups. Separate Build result not supplied; no new independent Qt/Windows tests. New WFS-OPT4.1 log: 21 samples over 99776 ms, initial 10 clips/18 visible/18 stored keys, at 10002 ms 12/18/30, at 40003 ms 14/30/42 and stable through stop. First count change supports intended hidden-key behavior after Split; exact edit operations not explicitly logged. Stop paint counters: 915 events, 11460 universe, 5520 candidates, 6240 drawn, 6339290000 total ns, 19883100 max ns; mean 6.928 ms, candidate reduction 51.832%. Sampled frame cache maximum 20736000 bytes, 8/8 proxies ready, process peak working set 441421824 bytes. One QWidgetWindow panelWindow top-level warning; no corresponding user-reported symptom. Log includes Playback, two successful promotions (one from gap), but no Export or active effectItems; H4 accepted on user report, not independent parity proof. Workload peaked at 14 clips/30 visible keys, below the suggested P6 representative workload of roughly 50–100 clips and 100–300 keys (suggestions, not hard thresholds). Preserve earlier accepted evidence; P6 remains open for one representative workload on 7169a6d, no OPT-4.4 implementation yet. Docs-only acceptance, no runtime changes or new ZIP. Historical feature branch not moved; continue full-source delivery lineage, verify head before new work.

## P6 acceptance and next checkpoint — 2026-12-04
See OPT4_3B_P6_ACCEPTANCE_2026-12-04.md. User accepts P6; OPT-4.3b functional closure on 7169a6d. Large-workload evidence remains outstanding and proposed for OPT-4.5/4.6; OPT-4.4 ready, not started.

## OPT-4.4a checkpoint
See docs/OPT4_4A_AUDIO_PCM_CACHE.md. Runtime 4dae42e delivered and A1–A5 user PASS 2026-12-06. Measured 97.72% block hit rate, 75-minute source ready, 64-block RAM cap and two project resets. See acceptance record for limitations; no controlled old/new speedup claim. Dense workload qualification remains planned at OPT-4.5/4.6.

## OPT-4.4a acceptance — 2026-12-06
See OPT4_4A_ACCEPTANCE_2026-12-06.md. A1–A5 user PASS at 4dae42e, Build not confirmed. OPT-4.4b ready; outstanding live eviction, mixed A/V/FFT and long workload evidence carried forward; no runtime changes.

## Supplemental endurance — 2026-12-06
See OPT4_4A_ENDURANCE_2026-12-06.md. Live PCM LRU verified over 1558 evictions with zero errors, resident cap 11.72 MiB, hit rate 98.53%; short QSV export 25.52 s/855 frames, accounting PASS. But 26m45s audio-only playback had 27 sustained drift resets, up to 710ms at reset. Historical A1–A5 PASS retained; do not claim long-playback stability. Proposed OPT-4.4a.1 clock diagnosis before OPT-4.4b, not yet authorized/implemented. Build not confirmed. No runtime changes.

## User confirmation of audible symptom — 2026-12-06
In response to the question about audible interruptions, slight stutter or skipped audio during the long playback and whether the application was minimized, the user confirmed an audible symptom and stated WaveformStudio was not minimized and remained on top ("có, tôi không có thu nhỏ WaveformStudio vẫn để nó ontop"). Exact type, timestamps and correlation with each reset were not supplied. This confirms a user-observable playback problem in the tested foreground scenario; it is not a log-only issue. Minimization is not required to reproduce it. No conclusion about other applications, OS scheduling, audio endpoint clocks, power state or root cause. Preserve PCM LRU PASS and prior functional A1–A5 results; long-playback stability remains open. Prioritize proposed OPT-4.4a.1 before OPT-4.4b: instrument pump/tick intervals, sink accepted/queued bytes and processed clock, state/error transitions, and actual transport time; diagnose and then apply a targeted correction without hiding resets or weakening sync thresholds. Retest on same long audio/effect workload and real-video A/V regression. Aim for zero sustained drift resets and no audible interruptions during a comparable >=30 minute uninterrupted run. No implementation authorized explicitly in this message; docs-only symptom confirmation, no new ZIP or build claim.

## OPT-4.4a.1 candidate delivery
See OPT4_4A_1_AUDIO_CLOCK.md. Runtime 13e005a, five-file overlay; 1832519 standalone checks PASS optimized and ASan/UBSan. New idle-state diagnostics and pump scheduling/buffer mitigation. Root cause and Windows long-playback result pending. Historical statements of proposed/not authorized above refer to earlier checkpoints.

## OPT-4.4a.1 Windows retest — 2026-12-06
See OPT4_4A_1_RETEST_2026-12-06.md. 31m18.618s uninterrupted transport, 3–4 audible interruptions reported, 1 reset versus prior 27 (different workload). D1 FAIL; three step-like clock losses correlate with >200ms pump-gap counter increases, max pump gap 498.156ms. PCM/accounting and observed diagnostics valid; D2/D3 partial, D4 activity only, Build unconfirmed. Proposed OPT-4.4a.2 dedicated audio service pending authorization; no runtime change. Prior candidate delivery and pending-retest statements above are historical.

## User confirms audible-event timing — 2026-12-06
User explicitly confirms that all three reported step-loss times match the audible interruptions (07:05, 13:37, 18:52 from Play; run 2 elapsed 425581, 817662, 1132811 ms). This corroborates the user-observable significance of the three measured clock losses of approximately 270, 230, and 269 ms, and their association with newly observed >200 ms pump-gap intervals. It does not prove which GUI/OS/backend operation stalled service or establish native starvation at an exact callback. A possible fourth audible event remains unverified. D1 remains FAIL. Prioritize proposed OPT-4.4a.2 GUI-independent audio service with bounded buffers and separate scheduling telemetry; retain PCM cache acceptance, transport policy and drift threshold. This message confirms symptom timing only; no new implementation, runtime or ZIP. Build unconfirmed, D2-D4 not fully accepted.

## OPT-4.4a.2 delivery
See OPT4_4A_2_AUDIO_SERVICE.md. User confirmed three symptom times and authorized worker isolation. Candidate c0e7efe delivered, six-file overlay, 180038 pure C++ checks PASS optimized and ASan/UBSan; Windows E1–E5 pending. No claim of actual audio continuity or proof of root cause. OPT-4.4b remains blocked on endurance/real-video regression acceptance.

## OPT-4.4a.2 acceptance — 2026-12-06
See OPT4_4A_2_ACCEPTANCE_2026-12-06.md. E1–E5 user PASS at c0e7efe, Build not confirmed. User 30m40s, log 30m58.329s continuous audio-only playback. Six >400ms GUI gaps while worker max108.866ms, minimum sampled queue120ms, zero resets/interruptions/read-write failures. 447 profile records, both PCM partitions reach their 48/16 caps later; two clean logical resets. Export 2556 frames/72.23s, accounting PASS. Functional closure; longer mixed A/V/effect and dense project evidence carried forward. OPT-4.4b ready, not started. No runtime change. Prior pending and proposed statements above are historical.

## OPT-4.4b delivery — 2026-12-06
See OPT4_4B_WAVEFORM.md. Candidate 16ab234, six-file overlay, 119811 standalone checks PASS optimized and ASan/UBSan. 5ms UInt16 immutable peak hierarchy preserves peaks at Fit, increases peak payload intentionally, batches dirty columns. Real scan/paint measurements and Windows W1–W5 pending. Accepted rollback c0e7efe. OPT-4.4c not started.

## OPT-4.4b acceptance — 2026-12-07
See OPT4_4B_ACCEPTANCE_2026-12-07.md. W1–W5 user PASS at 16ab234; Build unconfirmed. 75min waveform scan2.372s, seven shared envelopes2.33MiB, paint mean2.895ms, waveform0.259ms/paint, two logical resets. One initial-Play drift reset at1.398s with healthy worker/queue is an open startup check, not demonstrated recurring long-run starvation. No later resets, zero read/write failures, cache cap retained. Export3805 frames/88.03s, accounting PASS. OPT-4.4c ready, not implemented. Keep long mixed endurance, repeated first-Play checks and dense workload for final qualification. No runtime change. Earlier pending statements are historical.

## OPT-4.4c delivery — 2026-12-07
See OPT4_4C_AUDIO_ANALYSIS.md. Runtime 7f2e997, nine-file overlay, 118726 standalone checks PASS optimized and ASan/UBSan. Fused first FFT stage and exact-zero mono shortcut; demand-driven export retains original state/time semantics. Local 4096-window GCC O2 median FFT reduction7.9%, no claim of Windows/export speedup. Windows C1–C5 and Build pending. 16ab234 accepted rollback. OPT-4.4d not started.

## OPT-4.4c acceptance — 2026-12-07
See OPT4_4C_ACCEPTANCE_2026-12-07.md. C1–C5 user PASS at 7f2e997; Build unconfirmed. Two exports 855/1709 frames, both855 FFT calls, all accounting PASS. Preview19553 cumulative FFT calls, 30Hz sustained mixed run263.677s, no reset/idle/PCM errors, two logical resets. Remaining measured costs: Bars >50% render, paused scrubbing1359 FFT calls in4.951s; startup latency without reset, 4/7 held frames and distinct source analyzer RAM warrant targeted validation. No matching baseline export in attachment, no measured Lines/static-only export qualification. OPT-4.4d ready, not started; no runtime changes. Earlier pending statements historical.

## OPT-4.4d delivery — 2026-12-07
See OPT4_4D_INTEGRATED_VALIDATION.md. Candidate 39eb4be, seven-file overlay over 7f2e997. 71959 standalone checks PASS optimized and ASan/UBSan; near-seek model 1359->175 calls, combined model36240->5346, full-reset response parity. Cold-start and held-tail timing/diagnostics only, no clock or EOF policy change. Source Preview RAM and Bars hotspot remain measured follow-up. Windows I1–I6 and clean build pending. OPT-4.5 not started.

## OPT-4.4d validation result — 2026-12-07
See OPT4_4D_VALIDATION_2026-12-07.md. Runtime39eb4be I1 FAIL, I2–I6 user PASS, Build unconfirmed. Two attached-picture sources rejected metadata-video-count; 16-source proxy coverage vs23 video sources used, repeated resident reload; 592/1478 first-lookup misses. Raw seek refresh hit93.38%, no sustained audio resets across19 sink epochs, mixed run317.363s. Current four held frames explained by scheduled tail123ms beyond probed video end. Proposed OPT-4.4d.1 Proxy Coverage & Seek Recovery awaits authorization; keep accepted rollback7f2e997 and block OPT4.5. No runtime/ZIP changes. Prior pending statements historical.

## OPT-4.4d.1 delivery — 2026-12-07
See OPT4_4D_1_PROXY_COVERAGE.md. Candidate 312e2e8, nine-file overlay over 39eb4be. 57576 standalone checks PASS optimized and ASan/UBSan; synthetic attached-picture FFmpeg fixture byte parity PASS. Full project catalog, 64MiB retained index payload, synchronous bounded index adoption/reload, explicit unique moving stream mapping and request-correlated seek diagnostics. Windows R1–R5 pending; I1 not yet closed, Build unconfirmed. Earlier proposal notes historical.

## OPT-4.4d.1 acceptance — 2026-12-07
See OPT4_4D_1_ACCEPTANCE_2026-12-07.md. Runtime312e2e8 R1–R5 user PASS, both attached-picture originals verified, catalog27/27, 269/269 first cache hits and no user-seek loading paint. Three logical resets, 393.933s continuous audio,23 handoffs, no sustained reset or reported interruption. One110.442ms service gap with130ms queued; all accounting PASS. Residual effect/paint latency and Bars cost tracked, not functional blockers. OPT-4.4 integrated scope accepted, latest functional checkpoint312e2e8; Build unconfirmed, OPT-4.5 ready not started. No application/ZIP changes. Earlier pending statements historical.

## OPT-4.5 delivery — 2026-12-07
See OPT4_5_LONG_PLAYBACK_EXPORT.md. Candidate 3276855; five-file overlay over 312e2e8. Atomic Cancel/Commit gate, explicit export stage/heartbeat/terminal cleanup evidence, save-space preflight, playback run fields. 80011 standalone checks PASS optimized and ASan/UBSan. Qt/Windows L1–L6 pending; no actual endurance or export claim. Preserve 312e2e8 accepted functional rollback; no FFT/Proxy/audio/renderer or timeout change. OPT-4.6 not started.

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
