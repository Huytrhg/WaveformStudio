# OPT-2.1a - preview cadence diagnostic review (2026-11-30)

Runtime checkpoint: b9c75a14595197f7838e37a3520f05f6dde4edbb
Documentation base: 724e7212892d8877c1078fc8ffc225935e5704f5
Status: Loading fixed; functional checklist largely OK; playback smoothness remains open. User supplied Hybrid GPU Diagnostics after reporting slight stutter in both renderers.

## Observed metrics (user report)

| Metric | Value |
|---|---|
| Rolling paint rate | 18.9 FPS |
| Source PTS interval | 33.333 ms average, 33.333–33.334 ms range (~30 FPS) |
| Source rate metadata | 0.000 (unavailable; infer cadence from PTS) |
| Frames received / accepted / throttled | 823 / 823 / 0 |
| PTS gaps >50 ms / duplicates / non-monotonic | 0 / 0 / 0 |
| Frame format / size / handle | NV12, 1920x1080, NoHandle, 2 planes |
| Callback processing avg / max | 17.954 / 37.675 ms |
| QVideoFrame::toImage avg / P95 / P99 / max | 16.202 / 20.361 / 22.693 / 36.225 ms |
| Scale avg | 1.478 ms |
| paintEvent avg / max | 12.262 / 16.925 ms |
| Scene prep avg | 7.101 ms |
| Background rebuild avg / count | 7.044 ms / 562 |
| D3D11 render CPU wall avg / max | 0.607 / 3.022 ms |
| GPU composite Qt blit samples | 3 |
| Qt Spectrum paint samples | 0 |
| Video update requests / QWidget paint calls | 823 / 567 |
| Coalesced update requests | 262 (31.8% of video update requests) |
| Callback interval P50/P95/P99 | 37.285 / 42.052 / 46.437 ms |
| Oldest update-to-paint avg / max | 17.044 / 85.577 ms |
| Conversion failures | 0 |

The cumulative 57.7s measurement includes a ~29.5s callback gap and ~28.1s
paint gap, likely idle or pause time. Do not interpret cumulative 14.28
accepted FPS or 9.83 paint FPS as steady playing rates. The 18.9 rolling paint
FPS and coalescing count are useful, but paint calls are not unique displayed
frames. The diagnostics excerpt ends after native frame capability audit;
it does not show native presentation counters/timing. Three composite blits
and zero Qt Spectrum paints suggest mostly native GPU rendering in the sampled
Bars paints, but do not prove continuous native presentation. No matching
pre-patch FPS baseline establishes a regression.

## Interpretation

30fps has a 33.33ms budget. Callback processing and a paint together average
30.216ms if both occur for one frame, leaving limited GUI-thread headroom.
Do not add background build to scene prep or paint time; these are nested
timings. Conversion and paint/background work dominate CPU time. The D3D11
render call measures CPU wall time, not total GPU execution. The data do not
show a PTS-throttle drop or decoder timestamp gap. Stutter in both renderers
supports looking at shared conversion and UI work, not only DXGI. The 50ms
Spectrum sampling gate is not a video frame limit.

## Source-backed next optimization (not yet implemented)

Reviewed current mainwindow.cpp (blob a5d40e4b4f835b376f2db63c2e53e5f567620801).
SpectrumDisplay::paintEvent first calls paintVideoBackground on QWidget, then
for Bars/Particles rebuilds cachedGpuBackground by calling paintVideoBackground
again on QImage, even though successful native presentation or GPU composite
overwrites/covers the first background. In forced CPU fallback the same GPU
branch still performs GPU rectangle/gradient preparation and background cache
work despite not calling renderColoredRects. Prioritize eliminating redundant
background rendering and unnecessary GPU prep in selected CPU fallback.

Proposed narrow next patch:
- For GPU-capable Bars/Particles, prepare the GPU background once; only paint
  to Qt when the presentation actually needs it, preserving correct current
  image on native failure, blank/loading, still readback, empty bands,
  messages, HUD, effects and other Spectrum modes.
- Explicit CPU fallback should skip unused GPU prep and render the background,
  Glow, and Spectrum through their established CPU path once.
- Preserve native visibility/occlusion and current-frame readback fixes,
  actual committed image seek gate, color/alpha, transform, letterboxing,
  effects, project schema, audio and export. Do not blindly remove a paint
  that is needed for uncovered Qt regions; review fallback and exposure logic.
- Compare same project, viewport, effects, playing interval and rolling
  diagnostics before/after. Observe paint and background prep cost,
  accepted callback cost, coalescing, FPS and subjective stutter. Verify
  Loading does not regress and correct scene appears when paused.
- Only if necessary after this narrow optimization, evaluate faster
  NV12-to-preview-size conversion or moving conversion work off the GUI
  thread with proper frame lifetime/generation, color range/matrix and
  stride handling. Avoid lowering Preview quality or changing the PTS gate
  without evidence and explicit evaluation. No performance gain guaranteed.

No runtime source modified in this diagnostic review. No additional user
test required before planning the first optimization; no recording or
repeat export needed. OPT-2.1b remains pending.

## Implementation follow-up

The first two proposed optimizations are implemented in the candidate based
on 27003d5; see OPT2_1A_PREVIEW_PAINT_OPTIMIZATION.md. This review is the
historical before-patch baseline. No NV12 conversion/worker-thread change.
The missing GPU diagnostics section was traced to a missing %6 placeholder
in SpectrumDisplay::diagnosticsText and is corrected in the candidate.

## Post-patch results and conversion constraint

See OPT2_1A_PREVIEW_PAINT_RESULTS_2026-11-30.md. Both renderer Diagnostics
were supplied for 2584cc1. User explicitly rejected further NV12 conversion
experiments because the prior attempt was much worse. Preserve the existing
conversion/downscale pipeline; earlier speculative NV12/worker-thread options
are not authorized. The next optional low-scope target is HUD diagnostics
construction in the hot paint path, not video conversion.
