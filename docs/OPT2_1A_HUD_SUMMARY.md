# OPT-2.1a - lightweight live Preview HUD

Date: 2026-11-30
Development branch: feature/b4.3.3-gaussian-glow-filled
Base: 7a31e28ecb9ecb3c6132cc57cc065a4346320af0
Previous tested runtime: 2584cc13a3f755a89718da323a982545233d61d5
Runtime tested: dc0d8b00ca25cd06aaa8a6a5e5ddeed74faab35d
Status: Windows user Diagnostics received and OPT-2.1a accepted by user
on 2026-11-30. See OPT2_1A_ACCEPTANCE_2026-11-30.md.

## Motivation and constraint

The user supplied both renderer reports on 2584cc1: Hybrid GPU 23.5 rolling
paint FPS, paint average 9.537ms, 304/305 native frames, zero GPU errors;
CPU fallback 30.2 rolling paint FPS, paint average 6.706ms. See
OPT2_1A_PREVIEW_PAINT_RESULTS_2026-11-30.md for detailed metric caveats.
Both idle and regular HUD paint paths called runtimeStats().section(...) to
retain only the first line of the full GPU report. The full function contains
14 percentile calculations, each copying/sorting nonempty sample windows
(up to 4096 samples), and additional formatting/averaging. That work is
unnecessary for a live first-line counter. Its actual CPU cost is unmeasured.

Explicit user constraint: preserve NV12 QVideoFrame::toImage and existing
downscale; previous conversion experiments performed much worse.

## Change

- Add public const GpuRenderer::runtimeSummary() in gpurenderer.h/.cpp.
  It returns the same D3D11 frame path, successful frame count and
  fallback/error count as the original report's first line, formatting
  only scalar counters. No timing-window copies, sorting, percentiles
  or report construction. The status semantics are intentionally unchanged.
- Replace both runtimeStats().section('\n', 0, 0) calls in
  SpectrumDisplay::paintEvent with runtimeSummary(). Preserve the CPU
  fallback label, FPS-first text, HUD drawing, native visibility and
  refresh logic, all diagnostic counters and sample collection.
- Keep runtimeStats() and diagnostics() byte-for-byte unchanged. Full
  diagnostics continue to be computed when explicitly requested by the
  existing Diagnostics dialog.

Only three runtime files change: gpurenderer.h, gpurenderer.cpp,
mainwindow.cpp. No new dependencies, CMake or MOC changes. All conversion,
pacing, GPU/CPU rendering, cached background paint, Loading fix, seek gate,
Timeline, audio, FFT, shaders, export and project schema remain unchanged.

## Verification

Fetched current branch HEAD before editing. Static checks confirm exact
first-line format and scalar counter arguments, the two HUD call sites
replaced, no percentile/average/sort/full report call in runtimeSummary,
and unchanged full diagnostics. Removing the new summary function and
reverting the two call substitutions yields the previous cpp sources
exactly; header adds only the declaration and explanatory comment.
No Qt/D3D11 Windows build or runtime benchmark performed by assistant.
No new seek Gate test was necessary because no seek logic changed.
Expected less hot-path CPU work; no guaranteed FPS improvement.

## Delivery and rollback

Overlay contains only the three runtime files, exact Git blobs:
- gpurenderer.h: 04cc23a6187eb5baf08df0ae253ed2d66a2a6b4d
- gpurenderer.cpp: 5a04b9ec5611e9cc679f8f15aa5f4f5aa8799392
- mainwindow.cpp: a15ee34be7182cec9032c79607dc1561c95f2562

Use GitHub-generated delivery-only archive of these blobs. Do not merge its
partial tree into the development branch. Docs remain on GitHub. Roll back
these three files to 2584cc1 if needed; preserve paint optimization, b9c75a1
Loading fix, and OPT-1 CPU/QSV export fixes.

## Windows validation

1. Close running WaveformStudio, replace the three source files, rebuild
   Release and run. Use the same OPT-2 project, viewport and Bars settings.
2. Hybrid GPU: play 10-15s, note rolling HUD FPS and perceived smoothness.
   Click Diagnostics during Play and Copy all diagnostics. Confirm full
   device/runtime report with percentile sections remains available.
   Compare rolling paint rate (23.5 FPS before) and paint mean (9.537ms
   before), not pause-inflated cumulative FPS. Native should remain ACTIVE
   during normal Bars playback with no new errors.
3. Pause, seek and resume; confirm correct frame and no persistent Loading.
   Switch CPU fallback and back to Hybrid GPU; FPS HUD still readable.
   CPU baseline 30.2 paint FPS / 6.706ms mean (no target above source FPS).
4. Report short observations and Hybrid Diagnostics if needed. No recording,
   NV12 experiment or repeat export benchmark. If acceptable, record user
   acceptance and close OPT-2.1a, then proceed to OPT-2.1b Spectrum
   consistency. Do not claim acceptance solely from numerical FPS.

## Windows results follow-up

User reported 27.8 rolling paint FPS, 8.376ms mean paint, 2359/2391 native
GPU frames, zero GPU errors and full Diagnostics. See
OPT2_1A_HUD_RESULTS_2026-11-30.md for exact metrics and caveats. Preserve
runtime dc0d8b0. Subsequent user confirmation: smoother Preview,
Loading no longer present, OPT-2.1a accepted. No additional source
changes, repeat benchmark or user validation needed to close this phase.
See OPT2_1A_ACCEPTANCE_2026-11-30.md.
