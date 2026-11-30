# OPT-2 - Visual Consistency: shared Spectrum shapes and Dancing Particles

Date: 2026-11-30
Development branch: feature/b4.3.3-gaussian-glow-filled
Base: 6205d1c6658eab6bb7d3332c7eff943e5d0f608c
Earlier accepted rollback runtime: 6b067bfaa75b0dc977781bfbc95cfaf63c485e5b
Accepted runtime: a1acc6e2a54e878e8a327c93f9f388037e71cfaa
Status: ACCEPTED by user on 2026-11-30 for the shared-shapes checklist.
Initial cf11cb3 failed visibility; corrected Qt emit macro hotfix restored
both modes in both renderers. See OPT2_VISUAL_SHAPES_QT_EMIT_FIX.md and
OPT2_VISUAL_SHAPES_ACCEPTANCE_2026-11-30.md.

## User request and source findings

User approved Visual Consistency and said the prior Dancing Particles
Preview was deliberately simplified for GPU cost, unlike Export, making
adjustment difficult. Wants faithful Preview without excessive system
resources. This is user-reported visual discrepancy; no new paired
screenshots or performance measurements supplied.

At pinned base, mainwindow.cpp GPU mode 4 used a rectangle stem and
three stacked rectangle cap strips, plus a square halo with different
spread. CPU SpectrumRenderer mode 4 uses round-cap pen, round dot,
round halo and distinct spread formula. Both used the same stable
energy permutation but duplicated it. GPU Bars also used vertically
shifted gradient colors and square corners, different peak marker
geometry/alpha and rectangular halos versus the CPU renderer. Fixed
pixel minimums/radii made small Preview sizes disproportionate to HD.
Timeline canvas filled #101114 outside fitted video whereas FrameComposer
fills black; GPU Edge Glow used entire canvas instead of the fitted
target used by CPU/Export (including failure fallback). These are
source-backed discrepancies, not measured visual diffs.

## Implementation choices

- New pure C++ spectrumshapegeometry.h emits ordered shapes for Bars
  and Dancing Particles. Retain prior Export band interpolation,
  stable descending energy + pseudo-random placement, reference height,
  dot size/energy scaling, stem, cap, halo strength/radius, Bars rounded
  corners, peak marker and four halo layers. Cache particle permutation
  per thread/count; no repeated permutation sort on unchanged count.
  Bounds 8..128 columns, at most 6 quads/column. Fixed-size local arrays.
- SpectrumRenderer::forEachShape supplies shared Qt color (solid or
  interpolated gradient), particle lightening, alpha and bounds for
  both CPU painter and GPU batch. Qt uses original round pen/ellipse/
  rounded rect/peak painting; GPU applies Spectrum opacity once before
  alpha blending. Replace the prior GPU-only top-color offset for Bars
  with Export band color; no new vertical gradient. Shapes preserve
  per-band draw order (halo then core, peak if applicable).
- Timeline Bars/Particles design width 1920. Pixel-size details
  (min height, stem clamps, dot size, glow spread, rounded corners,
  peak cap) scale by actual width/1920; relative positions/heights
  keep existing canvas ratios. This intentionally normalizes 720p
  and 4K output design to 1080p. At 1920x1080 geometry matches prior
  CPU reference; not a bit-identical raster claim. Other Spectrum
  modes not modified. Legacy Source referenceWidth=0 preserves
  old CPU pixel units; Source GPU uses shared shapes at its canvas
  size rather than former simplified shapes.
- D3D11 colored rectangle API optional corner-radii vector; new 44-byte
  vertex has interpolated pixel-local coords and non-interpolated half
  extents/radius. One padded quad per primitive. Pixel shader analytic
  rounded-box signed distance and pixel-box overlap for thin geometry;
  one-pixel coverage ramp, same straight-alpha blending. Round dot
  and halo use square bounds with radius half side; capsule stem uses
  radius half width. This is analytic approximation to Qt coverage,
  not supersampling or guaranteed identical edges. Old no-radii caller
  branch retained. No extra draw call, target, readback, or change of
  native Present/fresh still readback.
- Per Dancing particle: 4 old quads -> 2 without glow, 5 -> 3 with
  glow, so 64/128 columns draw 128/256 or 192/384 quads, 6 vertices each.
  Vertex payload at 128 columns (no glow) 73,728 old bytes -> 67,584
  bytes; with glow 92,160 -> 101,376. Bars maximum 768 quads stays,
  vertex buffer 110,592 -> 202,752 bytes. These are calculated payloads,
  not measured CPU/GPU usage or FPS. Shader adds coverage work;
  performance must be evaluated on UHD 730. No full HD Preview render,
  CPU-forced Spectrum, new timer or additional full-frame copy.
- Timeline black aspect-fit letterbox (Source retains tint), common
  videoTarget helper for CPU background and Edge Glow region; GPU
  constant buffer retains 112-byte size, replaces padding with left/top,
  shader clips to fitted area and centers radial gradient there.
  GPU failure Qt Glow uses same area, including blank gaps. This does
  not change video scaling/transform or shader's four-stop gradient
  approximation. Glow spectrum halo is separate from Edge Glow effect.
- Preserve accepted raw FFT/state/smoothing, Sensitivity, Peak Hold
  timing, overlays and clip clocks, project schema, NV12 conversion,
  downscale, native presentation, seek Gate, HUD and export TCP
  transport. No changes to Bokeh GPU/CPU routes or shaders, other
  overlay algorithms, legacy source export transport, encoder settings.

## Verification

Executed exact pure C++ header Git blob
58af4879b69c0a8b80e0e30b051a9f07039e8c32 and test blob
293c57062b988b0094bff3f7b057c115bf7b801e with g++ C++17:
-O2 -Wall -Wextra -Werror -pedantic PASS 2,596,633 assertion checks;
-O1 -g -fsanitize=address,undefined PASS 2,596,633 checks.
Tests cover all 8..128 counts, both modes, glow and peaks, scale
1/3, 2/3, 2 with translated stage, stable permutation, bounded count,
legacy neutral reference at HD, original particle equations for size/
thickness/glow, Bars peak location/height and empty/unsupported input.
These are geometry assertions, not GPU or visual tests.

Qt sharedShapeAdapter test added to existing FrameComposer test suite
for both modes: same Qt colors and scaled coordinates/radii, CPU image
has coverage. Not executed (Qt6 SDK unavailable).
Static exact source comparisons confirm conversion callback,
native setup/Present/readback and Timeline state logic unchanged.
No Windows compile, HLSL compilation, hardware run, shader visual
comparison, new export test or benchmark by assistant.

## Delivery

Seven runtime/build files: CMakeLists.txt, mainwindow.cpp, gpurenderer.h,
gpurenderer.cpp, spectrumrenderer.h, spectrumshapegeometry.h (new),
timelinevisualsettings.h. Docs and tests stay GitHub. Roll back only
these files to 6b067bf and remove new header if required. Do not merge
delivery-only snapshot.

## Windows validation

1. Clean/Rebuild Release; select Hybrid GPU. Existing short OPT-2 project
   or test copy: single Dancing Particles clip. 64 then 128 columns;
   Particle Size low/mid/high, Thickness, Height and Scale, solid and
   gradient colors, opacity, Spectrum Glow off/on. Compare same Timeline
   moments across Hybrid GPU, CPU fallback and one fresh 1080p30 QSV
   export. Compare using common canvas scale, not absolute pixels.
   Fine subpixel stems/caps may differ due to rasterization or codec.
2. Check Play, Pause, seek, Resume; no Loading; HUD/Diagnostics confirms
   native-dxgi during Play, no new fallback/errors. Note perceived
   smoothness. If concerned, report a short Diagnostics snapshot while
   playing typical 64 and/or dense 128-column case with Glow; no screen
   recording. No promise of FPS gain. Earlier Bars 27.8 paint FPS is a
   historical checkpoint not a controlled Dancing Particles baseline.
3. Bars test solid/gradient/Peak Hold and glow; expected per-band uniform
   color instead of old vertical GPU shift, rounded corners. Try a
   non-16:9 source on Timeline with Edge Glow; black letterbox and Glow
   limited to video fit. Check one size/opacity/position keyframe.
   No need to re-run all accepted checklists or three encoders.
4. Report remaining visual differences by effect, renderer, setting and
   time; if needed paired stills. Do not close all OPT-2 on this candidate.
   Remaining source-backed work includes GPU Edge Glow gradient (four
   resampled stops and angle vs CPU texture), Bokeh GPU approximation
   and async lag, fixed-pixel details in other Qt Spectrum modes,
   keyframe and A/V/export regression/Cancel checks. Scope further
   patches to evidence. Bokeh and Edge Glow gradient shader changes
   deliberately deferred to avoid simultaneous unvalidated GPU rewrites.

## Visibility regression follow-up

The user reported both shared modes invisible, other modes normal, on
cf11cb3. The callback identifier emit collides with Qt's empty emit macro
at both geometry and Qt adapter layers, removing their callback invocation.
The old standalone tests omitted this macro and missed the defect.
See OPT2_VISUAL_SHAPES_QT_EMIT_FIX.md for reproduction and corrected tests. The initial seven-file
overlay must be followed by the two-header hotfix. Recheck visibility before
the previous checklist; no shader or timing change in hotfix.

## Final user acceptance (2026-11-30)

After hotfix a1acc6e, the user confirms Dancing Particles and Vertical
Bars visible in Hybrid GPU and CPU fallback, and the prior six-item
Visual Consistency checklist all OK. See OPT2_VISUAL_SHAPES_ACCEPTANCE_2026-11-30.md.
The installation and validation instructions above are historical; do not
require repeat checks solely for this checkpoint. Keep a1acc6e as accepted
runtime, retain 6b067bf as earlier rollback boundary. No new measured FPS,
GPU counters, pixel comparison or assistant-run Qt/HLSL tests. Remaining
Visual Consistency and full OPT-2 exit criteria still open.
