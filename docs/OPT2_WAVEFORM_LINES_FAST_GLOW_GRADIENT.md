# OPT-2 — Waveform Lines fast neon and Gradient

Date: 2026-12-02 (Asia/Ho_Chi_Minh)
Base Lines runtime: e674dbb1a02bb0bc74d24ddcab5af2ec17420b95
Last fully accepted non-Lines rollback: d1e8163577b8be8acd895c2cd413196ba757cfe3
Candidate runtime: d9a6b38c71df84d5622f7ecbdade83a992bc4e84
Delivery commit: d2050ef62879d19642b6dd4f5c47f27edc1f6246
Status: user L5c/d/e PASS; L5a/b remain stuttering. Superseded by d43190b8389e768dd99eed1d5662ede487f7cfb0; see OPT2_WAVEFORM_LINES_AUDIO_REACTIVE.md. OPT-2.3 accepted; full OPT-2 open, OPT-3 not started.

## User report and scope

User reports L1 (four mirrored curves/two colors), L2 (bump controls/motion), L3 (audio response/amplitude/color/neon), L4 (Pause/Seek/Replay consistency), L6 (save/reopen and Bars/Filled smoke checks) PASS on e674dbb. L5 not accepted: visible stutter. User requests optimization like Filled and an additional Gradient color option like Bars. Preserve the accepted geometry and audio/time formulas. Do not mark L5 or the new color mode accepted before Windows feedback.

Source audit: e674dbb rasterizes four separate paths and calls a separable sampled Gaussian once or twice per path (4 or 8 shadows). Each output pixel re-sums up to 25 samples per axis; the QImage allocation is replaced whenever cropped ROI dimensions differ. This is a concrete expensive path, not a measured Windows bottleneck diagnosis. No user FPS or per-stage export profile supplied for this report.

## Changes

- New spectrumlinesblur.h: alpha-only 16-bit intermediate planes; normalized Q16 weights and transparent zero boundary. For sampled sigma <=1, direct short Gaussian (up to three neighbors each side), with quantized weights. Above 1, three fractional-box passes per axis, matching the reference truncated discrete Gaussian variance. Rolling sums, row-major vertical, no division per pixel. Coefficients sum exactly to 65536. This is an approximation, not identical Gaussian pixels. Continuous fractional edge weights avoid whole-radius jumps; short-Gaussian/box transition and raster sampling can still alter halo appearance.
- Keep full-resolution quadratic paths, rounded pens, stroke widths, energy-dependent sigma and A/B/core paint order. Build each upper curve's one/two halo masks, reuse by reflection about cy for corresponding lower curve. Still draw all four cores. At most 2/4 computed shadows instead of 4/8; no new center stroke/fill. Off-stage upper ROI is retained if its reflection is visible. Pad by kernel support plus two sampled pixels. Base A shadow at neon=0 remains, as specified; second halo only for boost>1.05.
- Per-thread grow-only bucketed images, capped active masks at 640x360; reuse alpha/scratch/sums and two halo slots per upper curve. Clear/redraw active ROI each frame; no cross-frame cached pixels. Clear bilinear edge guard. Approximate upper bound 5.3 MiB of active image and plane storage per thread plus vector capacity/metadata. Allocation failure for QImage skips the halo but preserves vector core. Mask size, fractional-box approximation and mirroring can change the exact prior raster.
- Add LinesColorMode optional key: 0 Two Colors (default), 1 Gradient. Two Colors preserves independent A/B. Gradient uses the shared SpectrumGradient stops, presets/editor, reflected gradient phase and Linear/Smooth/HSV interpolation via SpectrumRenderer::colorAt, sampled at 49 points across full width. Same horizontal gradient on all four strokes; shape lag still independent. Neon uses blurred alpha coverage tinted along x, not convolution of each RGB plane, and bright cores use the same palette with the existing lightening formula. Translucent-stop RGB mixing and Qt gradients remain raster approximations. User can switch back to Two Colors without losing saved A/B. No change to common ColorMode or existing gradient behavior for other shapes.
- Timeline Preview and Export use shared settings/renderer. Source Lines uses actual source timestamp for gradient phase and source exporter starts at output frame time; no legacy accumulated phase offset for Lines. Optional default normalization/storage uses existing Lines extension mechanism. Default Two Colors omitted on save; nondefault Gradient mode requires updated reader. Color mode is discrete/non-animatable. Back up project before saving new properties.

Untouched blobs verified: spectrumlinespolicy.h, spectrumlinesaudio.h, spectrumglowblur.h, timelineaudio.cpp/.h, timelineexport.cpp, timelineexportframes.h, timelinespectrumframes.h, spectrumanalyzer.cpp, root Waveform Lines Doc.md. No deliberate changes to other geometry/blur, FFT/level/history, transport/preload/proxy, encoders or saving. Legacy extra FFT and cold history work remain; investigate with real profile if stutter persists.

## Verification

Standalone C++17 optimized (-O2 -Wall -Wextra -Werror -pedantic) and ASan/UBSan (-O1 -g, same warnings, -no-pie): 303411 checks PASS each. 396 sigma samples 0.05..4.00, exact coefficient normalization, impulse symmetry/mass, max 1D impulse total variation 0.0336275, max absolute normalized peak/sample delta 0.0223419 against sampled Gaussian; 1600 randomized small/degenerate mask cases, bit-exact rolling vs independent naive fixed-point reference, vertical reflection equivalence, dimensions and alias guards. These are kernel checks, not Qt pixel-level equivalence or Windows performance.

Synthetic alpha-plane microbenchmark (Linux g++, 80 iterations/setting, milliseconds/blur, includes new input copy; same mask and sigma in each comparison):

| Mask | sigma | Reference sampled Gaussian ms | New ms |
|---|---:|---:|---:|
| 320x48 | 0.8 | 0.144725 | 0.106554 |
| 320x48 | 2 | 0.229054 | 0.145686 |
| 320x48 | 4 | 0.429778 | 0.144471 |
| 640x96 | 0.8 | 0.599045 | 0.442989 |
| 640x96 | 2 | 0.994931 | 0.574321 |
| 640x96 | 4 | 2.16803 | 0.663644 |
| 640x240 | 0.8 | 1.82767 | 1.19858 |
| 640x240 | 2 | 2.9025 | 1.55053 |
| 640x240 | 4 | 5.96381 | 1.8317 |

Not a benchmark of Qt rasterization, actual Preview FPS, decoder or end-to-end Export. Mirror reuse is a source-level count reduction, not an additional measured throughput multiplier. Qt regression tests added for dual/gradient switching, transparent palette, phase, changing ROI/resize/replay, fixed-time composer parity in both modes and optional property validation. Qt SDK/Windows build unavailable, tests not executed. Local tested blob SHA: spectrumlinesblur.h 614be01a005fb0e178fe07146d68f5dd2cfecbd7; tests/project/test_lines_blur.cpp f960a39a1d61c70dbebfabfb1c9ccbb4ae982b0c. Published tree verified matches. Prior Lines policy/audio test not rerun this turn; corresponding blobs unchanged.

## Delivery

https://github.com/Huytrhg/WaveformStudio/archive/d2050ef62879d19642b6dd4f5c47f27edc1f6246.zip
Delivery-only branch delivery/opt2-lines-fast-gradient-d9a6b38 (never merge); exact nine runtime/build files verified against candidate tree:
CMakeLists.txt, effectclipeditor.h, effectprojectstate.h, mainwindow.cpp, spectrumexportframes.h, spectrumlinesblur.h (new), spectrumlinespainter.h, spectrumrenderer.h, timelinevisualsettings.h.
Dev-only four files tests/project/CMakeLists.txt, test_lines_blur.cpp, tst_project_persistence.cpp, tst_timeline_export_frames.cpp excluded. Archive bytes not downloaded/verified. Overlay on e674dbb, Run CMake -> Clean Project -> Rebuild Project (Release). Keep proxy caches. Roll back on a copy of project using previous runtime if needed.

## Targeted Windows validation

1. Retest L5 on same stuttering project and same preview size, ordinary 1x neon and higher neon (e.g. 3x/5x); check CPU/Hybrid, motion and brightness with Two Colors. Neon=0 retains base shadow by design. Compare measured Preview FPS and Qt Spectrum paint last/avg/max in Help > GPU Renderer Diagnostics if still stuttering; use comparable runs, avoid interpreting rolling paint rate as actual presentation FPS.
2. Select Lines > Color Mode > Gradient, choose Ocean Blue or Rainbow, edit stops, Linear/Smooth/HSV, Gradient Speed 0/positive. Confirm gradient follows strokes/halo, lag/motion unchanged; switch back and verify A/B. Save/reopen test copy.
3. One short QSV export with Lines, compare same timestamps with Preview; capture screenshot or profile if different/slow. Smoke-test Filled with Glow and Bars, no full rerun of previously accepted checklist.
User reports L5 and new Gradient/halo appearance before closing Lines. Preserve earlier five PASS items unless a regression is observed. No claim of cured stutter or full OPT-2 acceptance yet.

## Lines audio-reactive and lightweight sampling candidate (2026-12-02)

User reports d9a6b38 L5c/d/e PASS, L5a/b still stutter despite improvement, and bumps during near silence. Reference formula retains 0.35 floor at L=0. Candidate d43190b8389e768dd99eed1d5662ede487f7cfb0 deliberately replaces runtime Lines-only FFT level/history with 20ms stereo RMS activity, smooth -50..-12dBFS knee, finite interpolated release, zero-floor gain. Keep reference helpers and document unchanged, same bump shape/phase, Fast Glow/Gradient, transport and other modes. Skip unused legacy Lines envelope; keep shared raw bands. Lines Neon/speed displayed in x units and Preview-header Diagnostics adds audio/paint timings. 577843 pure C++ checks PASS each optimized and ASan/UBSan; Qt/Windows and real FPS pending. Overlay eleven-file delivery https://github.com/Huytrhg/WaveformStudio/archive/12ab967eb6258bb06a5f0a9274c1082c1206122b.zip on d9a6b38; never merge delivery-only tree. See OPT2_WAVEFORM_LINES_AUDIO_REACTIVE.md. Retest silence/music response, 1x/3x/5x neon, matching short export and diagnostics if stutter. OPT-2 remains open; accepted rollback d1e8163.

## OPT-2 final acceptance and workspace polish (2026-12-02)

User confirms R1-R5 PASS on d43190b8389e768dd99eed1d5662ede487f7cfb0: silence, quiet/loud response, smooth 1x/3x/5x neon, QSV parity. Together with previous D1-D6, P1-P6 and Lines results, closes agreed OPT-2 scope. See OPT2_FINAL_ACCEPTANCE_2026-12-02.md. Accepted rollback now d43190b. User requests five separate usability improvements. Candidate 85ef2c5ab48565e03b54e99e765daa3fe5f0609f adds Lines swatches, trim cursor, S pointer-cut mode with 1px dashed guide and existing linked split/Undo rules, borderless Audio waveform, double-click multi-media Import with serial queue and lifecycle guards. Ten-file overlay https://github.com/Huytrhg/WaveformStudio/archive/77f7510217844662d37209fc84e9a0c5287d8263.zip on d43190b, delivery-only tree never merge. 103786 pure C++ queue checks PASS each optimized and ASan/UBSan; new Qt cut-mode test not executed. No Qt/Windows build, physical cursor/swatch inspection or real batch decoder validation here. Accepted renderer/audio/export blobs unchanged; proxy scheduler only gains full-batch busy check. See WORKSPACE_INTERACTION_POLISH.md. Await targeted U1-U5 retest before accepting workspace candidate. OPT-3 remains planned, not started.
