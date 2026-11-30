# OPT-2 - Filled & Lines Soft Glow optimization

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Base: 6946ae33f71ed9f418c27bc9190d93854d8bcb5e
Accepted rollback runtime: bd6a76047a235079d04295774db9224122640ec7
Status: candidate; Windows user validation pending.

## Report and source cause

User reports Filled Waveform shakes/stutters strongly with Glow even at 3%.
User authorized the scoped fix. Both modes 1 (Lines) and 3 (Filled) use
SpectrumRenderer::paint in Qt Preview and Export. The B4.3.3 branch allocated
full-size premultiplied images each paint and re-summed every neighbour per
pixel in two passes. Any positive Glow paid this cost. The comment about
reduced resolution did not match actual full-size allocation. The nested
paint set its own opacity to 100, overriding gp.setOpacity(strength), and
the outer drawImage set opacity to 1. The intended line audio-peak multiplier
only changed glowIntensity in settings with glow=0 and was also ineffective.
This is a concrete code audit, not a measured diagnosis of user-machine FPS.

## Changes and deliberate scope

- New spectrumglowblur.h uses horizontal rolling sums and row-major vertical
  rolling column sums, O(width * height), with exact old per-pass integer
  floor and truncated in-bounds edge normalisation. Reciprocal lookup replaces
  integer division; exhaustive checks for divisors 1..65 and all channel sums.
  ARGB32 premultiplied channels are preserved. No change in blur radius or
  shape/gradient, no approximation beyond the existing two-box blur.
- Thread-local layer/scratch images and column sums reused at same size;
  clear/redraw each frame, no stale cross-frame content or GPU readback.
  Full canvas intentionally retained: no cropping/downsampling/radius change
  to risk clipping or blur/raster changes. Retained memory is two 4-byte-per-
  pixel images per active thread (about 15.8 MiB at 1080p, plus column sums),
  until resized/thread exit. Allocation failure skips halo but paints core.
- Paint full-opacity halo source, blur, apply combined opacity * Glow *
  Glow Intensity exactly once at composite, then draw unchanged crisp core.
  Zero opacity skips blur; zero Glow/Intensity bypasses halo. No newly
  introduced Lines audio-peak modulation: remove previously ineffective code
  instead of inventing a separate animation change. At 100% opacity and
  strength the old halo raster should match; intermediate Glow intentionally
  changes. Qt blending/quantisation still needs actual validation.
- Only application runtime/build files changed: CMakeLists.txt,
  spectrumrenderer.h, spectrumglowblur.h. No Bars, Particles, Circular,
  Edge Glow, Bokeh, Spectrum state, NV12, native Preview, seek gate,
  export transport or project schema change.

## Verification

Exact standalone C++ files tested locally:
- spectrumglowblur.h blob 54691e123bb758e516a6ddb4c309db9ac87b3252
- tests/project/test_glow_blur.cpp blob b97dc652567ec592823b01920e0653a53de81969

g++ C++17 -O2 -Wall -Wextra -Werror -pedantic and empty Qt-like emit/signals/slots
macros: PASS 6,069,910 checks. ASan/UBSan -O1 -g: PASS same checks. Includes
reference pixel equality across 2,592 small image/radius/pattern cases,
premultiplied invariants, padded strides/sentinels, reciprocal exhaustive
division and all 101^3 combinations of strength settings. Optional benchmark
compares the blur alone to independent naive reference and verifies equal
output at 640x360 radius 8 and 1920x1080 radius 11. One sample in Linux:
11.2763 -> 2.19416 ms and 150.623 -> 19.4249 ms respectively. Not Windows,
not Preview paint/FPS or end-to-end Export timing; do not extrapolate.
Added Qt spectrumSoftGlowStrength test for Lines/Filled including opacity,
Glow/Intensity and resize/replay. Qt SDK unavailable; Qt tests not run,
no Windows build/GPU validation. Standalone test integrated into project CMake.

## Windows validation

1. Release build; use same project/media and canvas size as reported.
   Compare Filled with Glow 0 and 3, then 10/50/100, same Radius and
   Intensity. Observe whether waveform/video playback is smooth, halo
   strength proportional. If still stuttering, provide HUD FPS and
   Help > GPU Renderer Diagnostics (Qt Spectrum paint and total paint)
   for Glow 0 and 3, same conditions; no recording.
2. Test Glow Radius and Intensity (including Intensity 0), Spectrum
   opacity including 0, solid/gradient and Lines. Confirm no stale halo
   after changing modes or resizing; pause/seek/resume.
3. One short QSV 1080p30 Export for Filled/Lines, compare matching
   times against Preview. Existing Bars/Particles/Edge Glow/Bokeh
   acceptance remains valid; smoke-check if convenient.
4. Do not mark this candidate or all OPT-2 accepted before user feedback.
   Roll back only these three runtime/build files to accepted base if
   necessary (remove the new header). No need to redo prior benchmarks.
