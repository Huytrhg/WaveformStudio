# OPT-2 - Edge Glow & Bokeh Visual Consistency acceptance

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Development branch: feature/b4.3.3-gaussian-glow-filled
Accepted runtime: bd6a76047a235079d04295774db9224122640ec7
Earlier accepted visual runtime: a1acc6e2a54e878e8a327c93f9f388037e71cfaa
Status: ACCEPTED by user for the six reported checklist items.

## Explicit user confirmation

"Tôi đã kiểm tra thành công tất cả các mục Edge Glow & Bokeh Visual Consistency. Hãy nghiệm thu và cập nhật tài liệu bàn giao trên GitHub."

The user confirms successful completion of the six final checklist items
supplied with the eight-file runtime overlay:

| Checklist item | Result (user report) |
|---|---|
| Edge Glow: gradient with at least five stops, Gradient Speed and Spread | Pass |
| Bokeh: Circle, Hexagon, Heart, Gradient, Blur and Glow | Pass |
| Bokeh: typical and near-100 particle count, smoothness | Pass |
| Compare Hybrid GPU, CPU fallback and QSV 1080p30 Export | Pass |
| Combined Bars/Dancing Particles with Edge Glow and Bokeh | Pass |
| Pause, Seek, Resume, no recurring Loading | Pass |

This is aggregate qualitative Windows user confirmation, not separately
measured FPS, resource usage, latency, native presentation/error counters,
Glow cached texture upload counts, export duration, A/V offset or pixel
differences. No separate report of every extra technical diagnostic
suggestion in the implementation note. Do not infer exhaustive all-settings,
GPU/CPU raster parity, performance improvements or release qualification.

## Accepted implementation and decisions

- Edge Glow shares EffectOverlayRenderer::prepareGlow and the cached
  512x512 premultiplied Qt conical gradient/radial feather texture,
  preserving all configured stops, strength, angle, diagonal fit,
  fitted video clip area and Screen blend. Persistent GPU BGRA shader
  texture (about 1 MiB) uploaded on QImage cacheKey changes. No additional
  full-frame staging readback. Animated spread/gradient/aspect can cause
  rebuild/upload work; quantitative cost not measured here.
- Timeline Bokeh shares cached 128x128 sprite, seed/positions, opacity,
  shapes, blur/glow, gradient and clip-local motion with Export.
  Intentional current-frame fidelity tradeoff: draw cached sprites into
  existing Qt video background during both Play and stills, removing old
  circular asynchronous overlay readback. Source circular GPU Bokeh
  remains. This is not a forced CPU Spectrum fallback; native Spectrum
  and Edge Glow paths remain. Dense Bokeh CPU sprite cost unquantified.
- Preserve previous accepted faithful Bars/Dancing Particles geometry
  and Qt macro-safe callbacks, Spectrum/overlay timing and response,
  Sensitivity, Peak Hold, FFT/cache, native D3D11 presentation,
  committed-image seek gate and fresh still readback, NV12 conversion/
  downscale, Paint/HUD optimization and OPT-1 bounded TCP transport.
  No project schema change. Small filter/alpha/codec/raster differences
  may remain. See OPT2_VISUAL_EDGE_GLOW_BOKEH.md for source audit,
  decisions, resource tradeoffs, test identities and runtime scope.

## Verification history

Previously executed exact pure C++ core blob
2880c2224801e897a437ce9b558ec22dfbb4f2b2 and test blob
049a7b0d55633261bc9050604ebee7acb1d39904: 1,056,029 assertions passed
optimized C++17 warnings-as-errors and ASan/UBSan, with Qt-like empty
emit/signals/slots macros. These are math assertions, not visual shader
or integration tests. Qt sharedGlowTexture and sharedBokehSprite tests
added but not run by assistant (Qt SDK unavailable); no assistant-run
Windows build/HLSL/hardware/performance validation. User confirms the
Windows final checklist. No new tests or runtime edits in this acceptance
update.

## Continuation

Freeze bd6a760 as latest accepted runtime and rollback boundary. This
commit changes documentation only. No new ZIP, rebuild or repeated
checklist needed. Earlier OPT-1, OPT-2.1a/b, Shared Overlay Timing &
Response and shared Spectrum shapes acceptance remain valid.

Before full OPT-2 acceptance, review exact current source and remaining
exit criteria in OPT2_PREVIEW_EXPORT_CONSISTENCY.md. Audit Lines,
Circular and Filled fixed-pixel details as warranted; they already share
Qt rendering. Distinguish evidenced visual gaps from hypothetical ones.
Confirm remaining keyframes/A/V, CPU medium/veryfast and QSV, bounded
transport, Cancel, output validation and safe saving. Reuse previously
accepted evidence, including OPT-1 benchmarks and recent QSV tests;
target missing evidence, no needless repeated benchmarks. Document
remaining deviations and obtain user acceptance before OPT-3. Preserve
NV12, native Preview, accepted Spectrum and overlay states and visual
paths. Do not alter runtime merely to close documentation. Wait for
user authorization of the next scoped implementation or final validation.
