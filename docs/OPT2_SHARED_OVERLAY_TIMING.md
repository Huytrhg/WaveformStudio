# OPT-2 - shared Timeline overlay timing and response

Date: 2026-11-30
Branch: feature/b4.3.3-gaussian-glow-filled
Base: 3e06f200d93e0c9a1bea46f1c44ded33ac203f9c (docs-only acceptance)
Earlier accepted runtime rollback: 2854e7753bf4aeac17a8f9c96f52b40b90d5bc4e
Accepted runtime: 6b067bfaa75b0dc977781bfbc95cfaf63c485e5b
Status: ACCEPTED by user on 2026-11-30 after all six checklist items
passed. See OPT2_SHARED_OVERLAY_ACCEPTANCE_2026-11-30.md.

## Source audit and design

Preview previously updated adaptive loudness baseline, transients, Zoom,
Shake, Pulse and Glow envelopes in setBands() at a 50ms wall-time gate;
ambient timer at 33ms updated Bokeh's second response. Export updated
the broad envelopes at output-frame cadence with response(rate,20),
and Bokeh used its own unscaled response per output frame. Preview
painted animated overlays using effectClock.elapsed(), including Pause.
Export Bokeh/Rain/Particles/Glow used clip-local time, Shake project time.
Preview Bokeh/Rain/Particles depended on framePulseEnergy; changing
ExposureSmoothing could affect other overlays. These are source-backed
differences, not new measured Windows visual failures.

New pure C++ Timeline overlay logic (timelineoverlaystate.h) and Qt adapter
timelineoverlayframes.h:
- Both Timeline consumers use accepted WfsTimelineSpectrum sampleIndex /
  sampleTime grid (30Hz). Clip start clamped off-grid as before. Raw FFT
  values are fetched through the existing Spectrum Bank::rawAt (256-entry
  cache); no duplicate raw cache, no new timer or FFT algorithm. Preview's
  50ms raw presence/message callback now requests the grid timestamp and
  does not perform scheduled envelope smoothing.
- Each selected reactive clip has independent scalar State, keyed by ID.
  Keep the existing WfsEffectPlan::at selection/precedence (one overlay per
  type). Evaluate missing grid samples, use animated properties at their
  sample time, prune inactive states. No repeated-position advancement.
  Cold start/backward/large jumps reconstruct at most 151 samples (~5s)
  per clip. This is intentionally approximate for long-history adaptive
  Zoom/Shake baseline. Reset with existing Spectrum reset on seek, edit,
  audio cache readiness, leaving, etc. No evaluation while Waiting/debounce.
- Existing Zoom/Shake transient calculation and baseline, attack/release
  coefficients calibrated at 20 updates/s; use elapsed time via
  1 - pow(1-rate, elapsedSeconds*20). Broad energy RMS*2.4 bounded [0,1].
  Pulse/Glow use own Smoothing. Bokeh uses independent broad energy at
  fixed smoothing 70 then existing sensitivity and second smoothing
  calibrated at 30 updates/s. Rain/Particles use own broad energy fixed
  smoothing 70; no dependency on active Exposure Pulse. For non-reactive
  Bokeh/Rain/Particles use zero energy and no history evaluation.
  Initial state starts at zero, first sample uses nominal 1/30s step.
  These are deliberate response changes, not gain/geometry changes.
- Time-driven overlay movement uses clip-local elapsed seconds in both
  consumers, including Shake (was project time in Export). Clock evaluated
  at actual requested pos, not a cap on output FPS. Pause freezes inputs.
  Extra Preview paint request when grid/state/still changes, not every
  20ms tick; video paints consume latest clock. Mark background dirty
  for changed non-Glow inputs/clock; Glow composed separately. Retain
  existing Spectrum paint and fallback logic. Source legacy timers resume
  when leaving Timeline.
- Bokeh Export paintBokehLayer accepts optional already-smoothed energy;
  skips old filter only when supplied, legacy source exporter unchanged.
  Existing circular Bokeh GPU path returns async cached overlay images.
  To avoid stale frozen stills, scheduled Timeline Pause/seek uses the
  existing Qt sprite for Bokeh, even in Hybrid. Keep Bokeh GPU path
  during Play and Source; no GpuRenderer changes. Playing Bokeh may
  still lag by async readback frames, and Qt vs GPU sprite appearance
  can differ. No promise of pixel equality across renderers.
- Existing effect geometry, property schema, keyframe interpolation,
  seed algorithms, shaders, alpha/glow color mapping and audio mixing
  unchanged. Scope is response/time inputs, not full visual parity.
  No changes to NV12/QImage conversion, native HWND, committed-image
  gate, Spectrum Sensitivity/Peak Hold, HUD, encoder/transport or
  project format. Extra FFT/history work can occur on overlay-only,
  non-30fps outputs or off-grid clip starts. Measure latency and
  performance on user's Windows machine before acceptance.

## Files / delivery

Eight runtime/build files: CMakeLists.txt, mainwindow.h, mainwindow.cpp,
timelineplayback.cpp (only explanatory comment), timelineexportframes.h,
spectrumexportframes.h, timelineoverlaystate.h, timelineoverlayframes.h.
Docs and tests are not in the overlay. Rollback to 2854e77 only for these
files; remove the two new headers. Do not merge delivery-only tree.

## Verification

Pure C++ core exact blob e7261c0c3722e5ffec3573d56fb02befa90f99c5
with unchanged accepted Spectrum header blob
1823cce0e438555b73addafadfcf3447eab66337.
Test test_overlay_state.cpp exact blob
f5b25caed141f812237067ac01ba1949874e8536.
Linux g++ C++17 -O2 -Wall -Wextra -Werror -pedantic PASS 26,812 checks;
ASan/UBSan -O1 -g PASS 26,812 checks. Includes all seven kinds,
cross-24/25/30/50/60fps schedules with animated response inputs,
irregular preview calls, repeated position, bounded cold/reset/prune,
range/silence response, shared raw-cache reads with Spectrum, independent
per-clip state, clip time and background change detection. Tests are
pure-state checks, not independent visual/integration cases.

Added test target and Qt test overlayTimeGridParity for all seven types,
same-time image comparison across five output FPS, repeated time and
end-of-clip. Qt tests NOT executed (Qt6 SDK unavailable). Static checks
confirm video conversion callback, native setup/presentation, accepted
Spectrum export loop, seek/transport (comment only), legacy source export
entry unchanged, shared FFT/reset, Bokeh override/still routing. No
Windows application build, real-media comparison or performance result
in this implementation step.

## Windows validation

1. Install overlay and Clean/Rebuild Release (two new headers in CMake).
   Use short existing project; keep accepted original project copy.
2. With same music/video, try Audio Zoom, Audio Shake, Exposure Pulse
   and Glow one at a time. Set an obvious strength, compare response
   during Play and after Pause (wait several seconds). Seek back to
   same time and resume. Check effect starts/ends, no inherited energy
   at next clip, no persistent Loading. Cold history approximation
   may differ, especially adaptive motion on long histories.
3. Bokeh, Rain Glass and Particles: audio-reactive on/off; compare
   motion phase, size/opacity response, Pause/seek and nonzero start
   positions. Try circles in Hybrid and CPU fallback/Qt-shape path.
   Paused Bokeh may change raster due to intended Qt sprite choice;
   report mismatch separately from timing. Check combined Spectrum
   with overlays and animated smoothing/speed or other keyframes.
4. Export one fresh QSV 1080p30 comparison with those short effects;
   compare matching times and same-start playback. If necessary use
   paired stills, no recording. Verify old Spectrum behavior and no
   Loading regression. Report relative effect timing, motion, appearance
   and responsiveness; if remaining discrepancy identify effect,
   properties, timestamp and renderer. Do not repeat all encoders.
   No claim full OPT-2 accepted until further visual checks.

## Final user acceptance (2026-11-30)

User: "Tôi đã kiểm tra thành công tất cả các mục Shared Overlay Timing & Response. Hãy ghi nhận kết quả và cập nhật tài liệu bàn giao trên GitHub."

The six final checklist items are accepted as an aggregate Windows user
report. Earlier validation instructions are historical; no need to repeat
them solely to close this checkpoint. Preserve 6b067bf as latest accepted
runtime. The previous rollback instructions apply only if this particular
patch is implicated in a new regression. No fresh measured performance
or exhaustive visual parity result, no assistant-run Windows integration
build/test, and no claim of complete OPT-2 acceptance. See
OPT2_SHARED_OVERLAY_ACCEPTANCE_2026-11-30.md for the checklist and next audit scope.
