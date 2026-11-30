# OPT-2 - Edge Glow & Bokeh Visual Consistency

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Development branch: feature/b4.3.3-gaussian-glow-filled
Base: ceeaf8c9380f6c7d777aade1d754f20e1d9bab55
Earlier accepted rollback runtime: a1acc6e2a54e878e8a327c93f9f388037e71cfaa
Accepted runtime: bd6a76047a235079d04295774db9224122640ec7
Status: ACCEPTED by user on 2026-11-30 for all six final checklist items.
See OPT2_EDGE_GLOW_BOKEH_ACCEPTANCE_2026-11-30.md.

## Source audit

At accepted HEAD, CPU/Export Edge Glow creates a 512x512 premultiplied
conical gradient (angle -90 degrees, every configured stop with alpha
205), multiplies by its radial feather mask, fits a square of diagonal
length, rotates clockwise by the clip phase and uses Screen blending.
GPU instead resampled the stops to four evenly spaced colors, used its
own atan2 orientation/phase and analytic radial fade. Differences in
intermediate colors, orientation and feather were expected. Fitted
Glow region/letterbox already corrected and accepted at a1acc6e.
Per-band Spectrum Glow is a different effect, unchanged.

At accepted HEAD Preview and Export Bokeh used duplicated Qt sprite and
motion formulas; circular no-gradient Bokeh in Preview during Play used
a simplified GPU power/exp radial falloff ignoring BokehGlow and
returned an older completed image via async staging/readback. Pause/
seek used Qt sprite. Hexagon/heart/two-color gradient used Qt sprite.
These were source-level discrepancies, not new measured user failures.

## Edge Glow implementation

- Shared prepareGlow returns implicitly shared cached QImage and
  GlowPose. Preserve exact prior Qt texture raster body, radius mapping,
  conical stops, 16-step feather, alpha, diagonal fit and screen blend.
  Shared silence threshold 0.008, opacity/energy power 0.72 and
  strength cutoff 0.001, wrapped angle from existing clip time.
- CPU cache uses actual stop vector equality, clamped radius and old
  radial-unit rounding (aspect), not rounded color-stop strings.
  Sort only on rebuild; angle/opacity/energy do not invalidate it.
  Thread-local one-image cache; CPU paint timing remains painter only;
  texture builds/hits now count GPU preparation as well.
- GPU uses same premultiplied BGRA pixels, one cached 512x512
  DXGI_FORMAT_B8G8R8A8_UNORM shader-resource texture (about 1 MiB) and
  clamp/linear sampler, created lazily. QImage cacheKey comparison
  avoids reupload for unchanged image; update only on cache change.
  32-byte constants hold strength, inverse diagonal, cosine/sine and
  fitted bounds. Shader clips to existing area, inverse rotates
  relative pixel coordinates and samples texture; premultiplied
  channels multiplied by strength once. Existing Screen blend
  src*(1-dst)+dst unchanged. No atan2 or stop resampling, no new
  render target, extra full-frame copy or readback. Unbind SRV after draw.
  Resource/pipeline creation uses local ComPtrs before committing
  resources; errors increment fallback/error counter. Move timing
  query begin after successful constant map. Existing native Present/
  still readback and CPU failure route preserved. Add cumulative
  "Glow cached texture uploads" to full Diagnostics, not live HUD.
- This aligns source Glow data and rotation; small raster/filter/
  alpha quantization and output codec differences may remain.
  Changing spread/gradient/aspect (including animation) may require
  rebuilding/uploading each changed texture. Real cost unmeasured.
  Source GPU Glow also now uses Qt reference texture.

## Bokeh implementation and tradeoff

- New overlayvisualmath.h and bokehvisuals.h centralize original
  Qt Export Bokeh motion and sprite creation. Reuse BokehExportSettings
  (moved to shared header), prior 128x128 premultiplied circle, hexagon,
  heart, blur/glow and optional second color. Preserve alpha, size,
  depth, direction, twinkle, stable seed and painter clipping/order.
  Precompute at most 100*9 stable hash seeds once; no per-frame seed
  trig or per-particle image allocation. Both callers keep existing
  cache invalidation and envelope behavior. Source legacy export
  filtering unchanged. Timeline energy and time unchanged.
- Deliberate routing change: Timeline Preview (including Hybrid)
  composites cached Bokeh sprites into the existing Qt video
  background for all shapes even during Play. This avoids a separate
  whole-area GPU readback and old-frame circular sprite mismatch, and
  removes Pause/Play shape switching. It is NOT a forced CPU Spectrum
  path; GPU still draws Spectrum/Glow and native Present when eligible.
  Legacy Source circular non-gradient Bokeh GPU path and its renderer
  implementation remain, using shared motion formula. No change to
  other ambient overlay algorithms. This trades GPU Bokeh draw for
  CPU sprite blits at current Preview size. Dense large sprites may
  cost more CPU; must evaluate on user's UHD 730, not assume gain.
  No new full-resolution Preview surface or timer.

## Verification

Exact pure C++ core blob 2880c2224801e897a437ce9b558ec22dfbb4f2b2
and test blob 049a7b0d55633261bc9050604ebee7acb1d39904 executed:
g++ C++17 -O2 -Wall -Wextra -Werror -pedantic PASS 1,056,029 assertions;
-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer PASS
1,056,029 assertions. Qt-like empty emit, signals, slots macros defined
before include. Covers old Bokeh motion formula over directions/counts/
depth/speed/size/twinkle/time/energy, 1080p/640x360 proportional sizes,
bounds/alpha, Glow cutoff/strength/rotation, inverse transform and
screen blend math. These are math assertions, not actual shader or
integration tests.
Added Qt sharedGlowTexture and sharedBokehSprite tests for cache reuse,
changed stops, fit/clip/center, texture/sprite shape and repeat-time
render. Qt SDK unavailable; NOT executed. No Windows compile or HLSL
compilation, hardware or measured performance/visual test by assistant.
Static exact comparisons preserve accepted video conversion, native
configuration/Present and readback, Spectrum shape batch and Timeline
state; Qt Glow raster body and legacy Bokeh audio filter unchanged.
GPU circular Bokeh implementation untouched, only scheduled call routing.

## Delivery and validation

Eight runtime/build files: CMakeLists.txt, mainwindow.cpp,
gpurenderer.cpp, gpurenderer.h, effectoverlays.h, spectrumexportframes.h,
overlayvisualmath.h (new), bokehvisuals.h (new). Tests/docs only GitHub.
Rollback this scope to a1acc6e if implicated; remove two new headers.

1. Clean/Rebuild Release. Test Edge Glow in a Timeline Bars or Dancing
   Particles clip, asymmetric gradient with at least five stops, speed
   0 and high, spread 5/20, audio response and silence. Compare Hybrid/
   CPU and same-time QSV 1080p30 export. Try non-16:9 fitted video.
   Native D3D11 should remain active during eligible Play. On fixed
   settings compare two Diagnostics snapshots; Glow draws should rise
   with audio, cached texture uploads should stay constant unless
   texture changes. Counter includes lifetime uploads and can begin
   above one; not an absolute assertion of one upload per project.
2. Bokeh circles, hexagon, heart with gradient on/off, Blur/Glow low/high,
   count typical and near 100, Audio Reactive on/off. Check appearance,
   movement, Pause/seek/Resume, comparable same-time Export. For Timeline
   Bokeh, old GPU Bokeh counter should not increase solely for scheduled
   Bokeh; earlier Source counts can remain. Observe Preview smoothness,
   paint/background cost if concerned. No screen recording.
3. Combined Bars/Dancing Particles, Edge Glow and Bokeh: verify native
   route, no invisible modes or Loading regression. One fresh QSV
   export sufficient for this candidate; no repeat all encoders.
4. Remaining OPT-2: other Qt Spectrum fixed-pixel details as warranted,
   keyframe/A/V and end-to-end CPU/QSV export, Cancel, validation,
   safe saving and bounded transport exit criteria. Keep accepted
   Spectrum geometry/state, Sensitivity, Peak Hold, shared overlay
   state, NV12, seek/image Gate, Paint/HUD and native presentation/
   fresh readback. No full OPT-2 acceptance yet.

## Final user acceptance (2026-11-30)

User: "Tôi đã kiểm tra thành công tất cả các mục Edge Glow & Bokeh Visual Consistency. Hãy nghiệm thu và cập nhật tài liệu bàn giao trên GitHub."

All six final checklist items confirmed on bd6a760. See OPT2_EDGE_GLOW_BOKEH_ACCEPTANCE_2026-11-30.md
for exact checklist scope. The preceding installation and validation
instructions are historical; no repeat tests, build or ZIP required to
close this checkpoint. No numeric performance or cache counters supplied;
do not infer that every additional technical diagnostic suggestion in
this note was measured. Preserve bd6a760 as latest accepted runtime.
Earlier rollback instructions apply only if this scoped patch is implicated
in a future regression. No new assistant-run Qt/Windows/HLSL tests.
Full OPT-2 exit criteria remain open.
