# OPT-2.1a - Preview paint optimization candidate

Date: 2026-11-30
Branch: feature/b4.3.3-gaussian-glow-filled
Base: 27003d57c15f6e2ecc0d48a8f88e8f162366d412
Known working Loading-fix runtime: b9c75a14595197f7838e37a3520f05f6dde4edbb
Status: Windows user Diagnostics received; intended paint routing and
reported performance improvement validated for the sampled Bars runs.
OPT-2.1a final visual/smoothness acceptance remains pending.

## Evidence and scope

See OPT2_1A_PREVIEW_CADENCE_REVIEW_2026-11-30.md for the user-supplied
before-patch numbers: 18.9 rolling paint FPS, ~30fps PTS, conversion avg
16.202ms, paint avg 12.262ms, background rebuild avg 7.044ms, 262/823
coalesced video updates, D3D11 render CPU wall avg 0.607ms. The cumulative
measurement includes a long idle/pause gap. Paint FPS is not unique video
or display FPS. Neither a gain nor regression magnitude is established.

The approved first two changes are confined to mainwindow.cpp
(old blob a5d40e4b4f835b376f2db63c2e53e5f567620801,
new blob 0c3d5a09476c294fbdabff08e23a9c37a01c4a2f).

## Implementation

- SpectrumDisplay::paintEvent selects a route before any GPU rectangle,
  gradient, scene, or background cache preparation. GPU-capable single
  Spectrum Bars/Dancing Particles with bands and usable dimensions use GPU
  prep only if Hybrid GPU is selected.
- Successful GPU composition computes the video background once in the
  existing cachedGpuBackground. Native presentation retains the existing
  DXGI path and blits that prepared image to the Qt backing surface, not
  recomputing transforms/scaling/effects. The backing blit is intentional
  for exposed regions; the complete native composite remains the displayed
  path. Current-frame or asynchronous GPU readback draws the returned
  composite directly, not a redundant initial background.
- If GPU render/readback fails or its QImage is unavailable, draw the
  current direct Qt background, message, original fallback Glow blend,
  and Qt Spectrum. Rare failure may still compute both backgrounds, by
  design to avoid showing stale/loading content. Retain native hiding,
  visibility-before-Present, exposed-region repaint and paused synchronous
  readback behavior. For Qt-only paths hide the native child before painting.
- Explicit CPU fallback uses the existing Qt Spectrum renderer and paints
  the background once, bypassing unused GPU Spectrum preparation entirely.
  This does not change the separate existing Bokeh effect backend policy.
  The GPU cache is invalidated on renderer change. Loading, no bands,
  tiny preview and special/multi-layer Spectrum keep Qt paths.
- Small diagnostics changes: counts direct Qt background paints and native
  backing blits since renderer reset; existing GPU build and scene counts
  remain. FPS appears first in HUD (CPU selection uses concise label).
  Fix missing sixth QString::arg placeholder so the previously omitted
  Direct3D device/runtime report appears in Copy all diagnostics.

No changes to timelineplayback.cpp/.h, timelinepreviewseek.h, gpurenderer,
QVideoFrame conversion/pacing, FFT/Spectrum sampling, audio, CMake,
export, project format, GPU shaders or visual effect algorithms.
GPU background reuse can alter when independently time-varying Bokeh
preparation is called; verify visual effects on Windows. This candidate
does not replace the GPU background cache with a direct GPU video texture.

## Verification and delivery

Reviewed source at pinned HEAD, used unique replacement anchors and static
checks for early routing, deferred direct paint, native exposure recovery,
existing current-frame readback flag, null-image fallback, HUD guard and
diagnostic formatting. Checked environment: no qmake6 / Qt6 Widgets or
Multimedia development packages available. No Qt application compile,
Windows runtime check or performance measurement was performed here.
Earlier Gate tests are historical, not tests of this candidate.

Overlay contains only mainwindow.cpp. A GitHub-generated delivery snapshot
uses the exact source blob from the development commit. Docs stay on
GitHub. Do not merge the delivery-only tree. Rollback only mainwindow.cpp
to the base / b9c75a1 blob if necessary, preserving the Loading fix.

## Windows smoke test (same OPT-2 project / viewport / effects)

1. Close running WaveformStudio, replace mainwindow.cpp, build Release,
   run. No new header, MOC or CMake changes.
2. Hybrid GPU: enter Timeline Preview while paused, confirm Loading
   clears; seek 0 / a later scene / 0 without Play. Resume and verify
   correct moving video/Spectrum and Playhead, no stale image.
3. Play a continuous ~10-15s interval, observe HUD FPS and smoothness,
   click Diagnostics while playing and Copy all diagnostics. Compare
   rolling FPS, paint mean/max, scene/background mean, callback times
   and coalescing to baseline. Full D3D11 report should now appear.
4. CPU fallback: play the same interval and observe FPS (now first in HUD),
   stutter and correct image, switch back to Hybrid GPU. If useful, copy
   CPU report. On a selected CPU single Bars run, GPU scene prep samples
   and GPU background builds should remain zero since renderer reset.
   For successful native GPU paints expect native backing blits rather
   than repeated direct Qt background paints; transitions or failure may
   legitimately count direct paints. Verify GPU path in Diagnostics.
5. If a visual issue occurs, report a short description and relevant
   WFS-PREVIEW lines. No screen recording or full export benchmark.
   Retain previous QSV validation unless a relevant regression appears.

The shared full-resolution NV12 QVideoFrame::toImage and downscale remain
unchanged. The full GPU runtimeStats text is still generated for the GPU
HUD; it may be another profiling overhead if needed later. Do not promise
25-30 FPS, or decide to change NV12 conversion/threads or Spectrum pacing
before measuring this candidate.

## Windows results follow-up

See OPT2_1A_PREVIEW_PAINT_RESULTS_2026-11-30.md for both user reports and
interpretation. Hybrid GPU 23.5 rolling paint FPS, 304/305 native frames,
no errors; CPU fallback 30.2 rolling paint FPS, zero GPU scene prep/builds.
Preserve NV12/QVideoFrame conversion and downscale at explicit user request.
A lightweight HUD summary is a possible next optimization; no new runtime
change made in that review.
