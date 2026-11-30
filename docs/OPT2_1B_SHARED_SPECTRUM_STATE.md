# OPT-2.1b - shared Timeline Spectrum sampling and response

Date: 2026-11-30
Development branch: feature/b4.3.3-gaussian-glow-filled
Base: 0f7596a4e9c3016b1a1ac919b067cf1b3a465a8c
Accepted rollback runtime: dc0d8b00ca25cd06aaa8a6a5e5ddeed74faab35d
Status: OPT-2.1b ACCEPTED by user on 2026-11-30 at runtime
2854e7753bf4aeac17a8f9c96f52b40b90d5bc4e.
Basic Bars comparison was positive on a506d35. Sensitivity follow-up
and all six final checklist items subsequently confirmed. See
OPT2_1B_ACCEPTANCE_2026-11-30.md and OPT2_1B_SPECTRUM_SENSITIVITY.md.

## Current source audit

- TimelineAudio::spectrum(pos) mixes a forward 2048-frame window from
  pos*48 at 48kHz stereo signed Int16, then calls WfsTimelineFft::bands.
  Timeline export reads the corresponding forward window from its mixed
  PCM cache and calls the same FFT helper. Both use WfsAudioRules for
  scheduled regions/gain and PCM clipping. Cache readiness and decoded
  source availability can differ; no proof of identical PCM on all inputs.
  Do not substitute legacy Source Preview SpectrumAnalyzer's centered
  window, 44.1kHz and spectral enhancements for this Timeline path.
- Preview sampled mix at a nominal minimum 50ms wall-clock gate and
  independently smoothed displayed bands on a 16ms timer, while export
  sampled at output frame positions and scaled response by output fps.
  Mode 4 response differed. Preview Peak Hold used eight delivered ticks;
  export intended approximately 264ms. Preview multi-layer rendering
  reused a single global band/peak history; export kept per-ID memory.
- The baseline OPT-2 project used one 64-column Bars layer with gradient,
  Peak Hold/Glow/gradient speed disabled. Observed bar heights differed;
  not a basis for amplitude calibration. Geometry/raster differences,
  overlay clocks and A/V timing are separate concerns.

## Implementation and decisions

New pure C++ header timelinespectrumstate.h and Qt adapter
timelinespectrumframes.h are used by both Timeline consumers.

- Global fixed 30Hz project-time grid, integer ms sampleTime=floor(k*1000/30).
  Select the latest sample not after requested position, with first sample
  clamped to each Spectrum clip's actual start if off-grid. Evaluate missing
  grid steps in order. Rendering settings (geometry and phase) still use
  actual clip-local position via shared spectrumClipSettings; response
  settings use the sampled time. Hold band values between grid steps.
  No interpolation of intermediate video/output frames in this first pass.
- Keep original 30fps export Bars/Circular/Filled attack 0.52, release 0.32;
  Lines release 0.08 + 0.92*CurveReleaseSpeed/100. Dancing Particles use
  existing Preview mode 4 rates 0.34/0.22 in both. Scale coefficients
  with actual elapsed sample ms. Peak Hold uses absolute 264ms deadline
  and decay 0.24 normalized units/sec after expiry. Track each clip ID
  separately, prune inactive state, share raw FFT cache across layers.
- Same input sample history and uninterrupted project-time evaluation
  give identical numeric state at the same grid time independent of
  Preview timer delivery or output FPS. No state advances on a repeated
  position, including Pause. Explicit seek, edit, cache readiness change,
  leave/end reset state and raw cache. Media segment transitions preserve
  active Spectrum history while loading; no evaluation during Waiting
  or debounced seek. Cold starts/backward/large jumps reconstruct from
  clip start or at most 150 preceding grid steps (151 FFT windows per
  clip, ~5s). This is deliberately bounded and approximate for long
  histories; not a guarantee of exact Peak Hold after arbitrary seek.
  A synchronous reconstruction can increase paused seek latency.
  Cache holds at most 256 raw timestamps per bank; no project-length cache.
- MainWindow owns Preview bank and passes per-layer values to both
  SpectrumDisplay widgets. Scheduled Timeline bypasses the legacy
  motionTimer smoother. Multi-layer CPU paints each layer's own state;
  single GPU-capable layer feeds existing native Bars/Particles path
  with its primary state. Native/fallback paint code remains unchanged
  except the multi-layer draw inputs. Keep old 50ms raw envelope gate
  for non-Spectrum overlay energy; setBands still updates those envelopes
  but does not smooth Timeline display a second time. Overlay wall clocks,
  smoothing and effects remain separate work.
- FrameComposer uses same adapter, obtaining historical/intermediate raw
  FFT from export mixed cache via supplied sampler. Reuse current raw
  bands when sample timestamp equals frame position. Retain existing
  raw per-output-frame overlay inputs and response. On 30fps regular
  aligned frames no additional history FFT is required in steady state;
  off-grid starts, non-30fps outputs or jumps can add FFT work. Check
  cancellation inside the new PCM sampler. Existing fft/read profiling
  counts current-frame reads; additional historical FFTs within compose
  are included in compose timing.
- No FFT, audio mix, decoder/NV12, seek Gate, GpuRenderer, native presenter,
  HUD, encoder/transport, project format, source analyzer, legacy source
  export, effect rendering/shader or output geometry algorithm changes.
  Both GPU and CPU Spectrum raster paths remain as before; same numeric
  state is not a bit-identical pixel guarantee.

## Runtime overlay

Only these eight changed/new runtime/build files:
CMakeLists.txt, mainwindow.cpp, mainwindow.h, timelineplayback.cpp,
timelineexport.cpp, timelineexportframes.h, timelinespectrumstate.h,
timelinespectrumframes.h. Tests and docs remain on GitHub.
Rollback these files to base/accepted runtime (remove new headers);
never roll back earlier Loading or OPT-1 fixes.

## Tests and limits

- Executed exact pure header Git blob 29c8407c1b7cd32142b408bf35978770b98495ba
  and test blob 1a8516734f05bb838cdd8d02da0e1962b5d0e058 on Linux.
  C++17 -O2 -Wall -Wextra -Werror -pedantic: PASS 25,441 checks.
  ASan/UBSan (-O1 -g -fsanitize=address,undefined): PASS 25,441 checks.
  Includes integer grid inversion, off-grid clip start, actual 24/25/30/50/60
  output schedules and irregular Preview delivery with identical synthetic
  inputs; repeat position, per-clip response, prune/reset, bounded cold
  warm-up/slow release tolerance on tested bands, cache reuse/eviction,
  Peak Hold duration/decay and mode-specific coefficients.
- Added standalone test to tests/project CMake and Qt integration test
  spectrumTimeGridParity in tst_timeline_export_frames.cpp, comparing
  composed images at 2s across five output rates with same synthetic
  sample provider and Peak Hold. The Qt test was NOT run (Qt6 unavailable).
- Static inspection checked shared call sites, source/scheduled timer
  split, per-layer render, unchanged actual seek Gate and native paint
  path, cancel check and preserved envelope gate. No Windows application
  compile, runtime performance, export, visual or real media parity
  measured here. Standalone tests do not validate Qt integration.

## Windows validation sequence

Start with original OPT-2 project and same settings (Bars, 64 columns,
gradient, no Peak Hold/Glow/animated gradient). Replace eight files,
Clean/Rebuild Release (new headers in CMake). Hybrid GPU: Play from
start; Pause at e.g. 8s and 15s, verify correct scene, stationary bands,
seek 0 and back, resume. Note latency, smoothness and whether Loading
remains fixed. Export one fresh 1080p30 QSV video and compare matching
timeline positions, including heights and response during sequential
playback. CPU fallback can distinguish numeric timing from raster
differences. If convenient, paired still screenshots at same position;
no recording while running the app. Report whether the discrepancy is
reduced, not simply FPS. No need to rerun all encoder benchmarks.

After basic Bars case: check Peak Hold, Lines/Particles and two overlapping
Spectrum clips with different modes, boundaries and replay. Compare
24/60fps exports if needed after 30fps baseline. Long/overlap seeks
may do more synchronous history work; assess responsiveness before
acceptance. If data mismatch remains, inspect common sample timestamps,
raw audio availability and numeric bands separately from renderer
geometry/color. Do not compensate amplitude by guessing. If performance
regresses, profile history reconstruction and steady sampling before
changing accepted video conversion or renderer. Do not mark OPT-2.1b
accepted until user confirms the required behavior; remaining overlay
envelopes/raster/animation consistency work is not covered by this patch.

## User result and sensitivity follow-up

User: "Tôi thấy cũng đồng bộ với nhau rồi đó, như vậy đủ để nghiệm thu chưa?"
This is positive qualitative evidence in the simple Bars test context.
At that point no explicit confirmation of other modes, Peak Hold, overlap,
numerical parity, export timing or all regression checks had been supplied.
The user requested Spectrum Sensitivity (response, not height), implemented
at 2854e77. The subsequent user confirmation of all six Sensitivity
checklist items closes OPT-2.1b. Preserve a506d35 as the earlier positive
basic checkpoint and 2854e77 as the accepted runtime. See
OPT2_1B_ACCEPTANCE_2026-11-30.md. No new measured export timing or bit-exact parity claim.
