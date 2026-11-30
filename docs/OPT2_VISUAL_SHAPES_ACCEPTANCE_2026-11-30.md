# OPT-2 - Visual Consistency shared Spectrum shapes acceptance

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Development branch: feature/b4.3.3-gaussian-glow-filled
Accepted runtime: a1acc6e2a54e878e8a327c93f9f388037e71cfaa
Initial visual candidate: cf11cb3d9da1bb2dc75ac42c1340e8b1f03da428
Earlier accepted overlay runtime: 6b067bfaa75b0dc977781bfbc95cfaf63c485e5b
Status: ACCEPTED by user for reported shared-shapes visual checklist.

## User confirmation

"Dancing Particles và Vertical Bars đã hiển thị trở lại trong Hybrid GPU và CPU fallback. Và mình cũng đã tự kiểm tra checklist Visual Consistency trước đó. Mọi thứ ok rồi nhé"

The user confirms the two formerly invisible modes render again in both
Hybrid GPU and CPU fallback, and the six previous checklist items:

| Checklist item | User-reported result |
|---|---|
| Dancing Particles shape, Particle Size, Thickness, Height and Scale | Pass |
| Gradient, Opacity and Glow low/high | Pass |
| 64/128 columns and Hybrid GPU smoothness | Pass |
| Dancing Particles Preview vs QSV 1080p30 export | Pass |
| Bars, Peak Hold and Edge Glow | Pass |
| Pause, seek, Resume, no recurring Loading | Pass |

This is aggregate qualitative confirmation, not separate test measurements.
No new numeric FPS, GPU error/native-presentation counters, shader execution
trace, A/V offset, export duration, pixel diff or independent per-setting
results were supplied. Do not infer comprehensive raster equivalence or
exhaustive all-media/all-resolution validation.

## Accepted scope and regression history

User requested more faithful Dancing Particles than the prior simplified
GPU rectangles while avoiding excessive system resource usage.

- Shared Bars/Dancing Particles geometry and band color/alpha generation;
  rounded bars, round dot and halo, capsule stem, stable pseudo-random
  particle order, Peak Hold geometry. Timeline reference width 1920;
  relative pixel details scale across Preview, 720p and 4K. HD Export
  geometry was reference; no promise of bit-identical rasterization.
- D3D11 analytic rounded-quad antialiasing in existing batch and native
  presentation path. No new render target or full-frame staging/readback
  requirement introduced by this patch. Calculated particle quad reduction
  does not establish actual measured GPU/CPU utilization. Wider vertices
  and pixel coverage work remain design tradeoffs.
- Black Timeline letterbox, fitted Edge Glow region; preserve Source
  pixel-unit convention. Edge Glow gradient/angle parity is separate
  remaining work, as is Bokeh GPU raster/async lag.
- Initial candidate cf11cb3 caused both modes invisible because the
  identifier emit collided with Qt's empty signal macro, removing
  callback invocation in both new shared shape helpers. Corrected
  a1acc6e renamed callbacks to appendShape in two headers only. Previous
  standalone tests omitted Qt macro context; corrected regression test
  explicitly includes it. No change to geometry/shader in hotfix.
- Preserve accepted Spectrum and Overlay Timing/Response, Sensitivity,
  Peak Hold, FFT, NV12 conversion/downscale, committed-image gate,
  native presentation/fresh still readback, Paint/HUD and OPT-1 bounded
  TCP export. No forced CPU fallback or new project properties.

## Verification history

Previously executed exact pure C++ geometry core ef7bc704800755f53121ffefa0ae6ab14c23fbf9
and test f3631802a37061a910e3a808387a7fda3a2bda04 with empty emit macro:
2,596,633 assertions passed optimized C++17 warnings-as-errors and
ASan/UBSan. Original macro-context failure reproduced as FAIL 16.
See OPT2_VISUAL_SHAPES_QT_EMIT_FIX.md and OPT2_VISUAL_SPECTRUM_SHAPES.md.
Qt sharedShapeAdapter test added but not run by assistant; no Windows
build or HLSL compiler/runtime run by assistant. User confirms actual
Windows visibility and checklist success. No new tests executed in
this acceptance-only update.

## Continuation

Freeze a1acc6e as latest accepted runtime rollback boundary. This commit
changes documentation only; no new overlay, rebuild or repeat checklist
required. Earlier OPT-1, OPT-2.1a/b and Shared Overlay Timing & Response
acceptance remain valid.

Full OPT-2 still in progress. On user authorization, inspect exact HEAD
for remaining visual deviations, starting with Edge Glow gradient/phase
(GPU four resampled stops versus CPU texture), then Bokeh radial/async
difference and remaining Qt modes' fixed-pixel details as warranted.
Review keyframe/A/V/export/Cancel and safe-saving exit criteria in
OPT2_PREVIEW_EXPORT_CONSISTENCY.md; reuse accepted evidence rather than
unnecessarily repeat benchmarks. Do not reopen accepted timing/state,
force CPU fallback or alter NV12 to chase visuals. Keep user priority
faithful Dancing Particles with modest resource usage. OPT-3 follows
full OPT-2 acceptance, not this individual checkpoint.
