# OPT-2 follow-up — Waveform Lines Bump

Date: 2026-12-02
Accepted rollback: d1e8163577b8be8acd895c2cd413196ba757cfe3
Acceptance documentation checkpoint: a105a0091a0185b309893864dec9752c89d670d7
Candidate runtime: e674dbb1a02bb0bc74d24ddcab5af2ec17420b95
Delivery commit: 0f829e435d5ad1a9f20119af5cc9b2dc904ebd48
Status: L1-L4/L6 PASS by user on e674dbb; L5 not accepted (stutter). Superseded test candidate: d9a6b38c71df84d5622f7ecbdade83a992bc4e84; see OPT2_WAVEFORM_LINES_FAST_GLOW_GRADIENT.md.

Authoritative reference: repository-root Waveform Lines Doc.md, blob bdb0ca97fd6137918d55ec37f75ece69cbf10de0 (unchanged). User accepted OPT-2.3 and P1-P6 except Lines design. Do not reopen accepted non-Lines work or start OPT-3 yet.

## Implementation and mapping

Replace the mode-1 cosine pulse/high-band geometry with one or two seeded Gaussian bumps. spectrumlinespolicy.h implements the reference prand, cycle, smoothstep, envelope, sigma 0.16, bump weights 1 and 0.62, amplitude and glow equations, two independent phases t and t+lag, and four mirrored paths. Endpoints close exactly on cy; no filled area. Qt renderer spectrumlinespainter.h draws reference quadratic midpoint paths with rounded caps/joins, pass A/B neon shadows and pass C bright core. Shared renderer for source/timeline Preview and Export. Other Spectrum modes retain their rendering and existing 64-band audio pipeline.

New clip defaults for Lines: position X50/Y85, width 70%, points 64 (16..160), 2 bumps (1..2), amplitude 100% (10..250), A white #ffffff, B yellow #ffe600, move/shape speed 1.0, lag 0.12s, neon 1.0. Existing clips retain placement, scale and opacity. New numeric speed/neon sliders store tenths; speed range 0.1..10, neon 0..10. Lag stores hundredths, range 0..1s. Points/count are discrete, not keyframed; supported continuous numeric properties use existing animation evaluation. Speed is evaluated at current time, not integrated over changing keyframes. Shared Position, Scale and Opacity remain applicable; common band count, height, thickness, gradient, peak hold, sensitivity and glow controls do not drive the new Lines geometry. Legacy properties remain stored. New optional property defaults preserve old project loading; nondefault new settings/keyframes require new reader. Save a test copy for rollback.

## Audio/time and raster adaptations

spectrumlinesaudio.h uses a 2048-point double FFT, Hann window, mono PCM, reference 20log10(abs(X)/1024*6+1e-8), byte-domain clamp, first 768 bins and sampled-bin rounded average after 0.82/0.18 smoothing. Distinguishes no audio (0.05) from valid silence (0). Timeline uses actual mixed PCM, common fixed 30 Hz sampling and clip-local shape time. History reconstruction is bounded to 151 samples from zero (omitted earlier IIR contribution negligible, not literal infinite history). Raw spectra cached in bounded 256-entry LRU; reset on applicable PCM/region/source changes. Source mode retains source PCM window/sample rate conventions and existing analysis readiness. Source shape clock uses media position; source export uses frame index/fps. This is intentionally frame-rate independent and deterministic on seeks, not a claim of exact browser Web Audio sample timing or identical per-output-frame smoothing. Timeline uses ms time grid and existing mixer; missing PCM during preparation may produce no-audio level until ready.

Stroke minima scale from a 1920-wide design reference to keep Preview/Export proportions. Neon uses separable sampled Gaussian on cropped masks bounded to 640x360, truncated at 3 sigma, with downsampling for large sigma; bright vector cores remain at target resolution. Qt rasterization, source-over blending and sampled halo approximate browser canvas shadow, not pixel-for-pixel reproduction. Glow=0 leaves reference base A shadow (boost=1). Reusable per-thread scratch masks; high-resolution paint performance not measured. Other modes, decoder promotion, proxy formats/cache, audio transport and encoder/safe-saving logic are not intentionally changed.

## Delivery and validation

Download https://github.com/Huytrhg/WaveformStudio/archive/0f829e435d5ad1a9f20119af5cc9b2dc904ebd48.zip (archive-only delivery branch delivery/opt2-lines-bump-e674dbb; never merge). Contains exactly 17 runtime/build files, verified against candidate Git tree/blob contents, not downloaded ZIP bytes:
CMakeLists.txt; effectclipeditor.h; effectprojectstate.h; mainwindow.cpp; spectrumanalyzer.cpp; spectrumanalyzer.h; spectrumexportframes.h; spectrumlinesaudio.h; spectrumlinespainter.h; spectrumlinespolicy.h; spectrumrenderer.h; timelineaudio.cpp; timelineaudio.h; timelineexport.cpp; timelineexportframes.h; timelinespectrumframes.h; timelinevisualsettings.h.
New headers: spectrumlinesaudio.h, spectrumlinespainter.h, spectrumlinespolicy.h.
Development-only tests/project/CMakeLists.txt, test_lines_bump.cpp, tst_project_persistence.cpp, tst_timeline_export_frames.cpp are not in delivery.

Standalone C++17 optimized -Wall -Wextra -Werror -pedantic and separate ASan/UBSan runs: 275595 assertions passed in each. Checked all numeric examples from reference, symmetry, closed endpoints, zero lag, scaled geometry, randomized parameters, Gaussian kernel, independent DFT bins, smoothing and quantization, missing/silent PCM, 24/30/60 timeline sampling parity, random seek and bounded repeated backward seek LRU. Tested blobs: spectrumlinespolicy.h eef025598f07cefaebf1e77b1adfac03c551dd92; spectrumlinesaudio.h c9627a24ea3f30094d0e580df5145fbe6fecb2a6; tests/project/test_lines_bump.cpp 03a057a81cc2b8d2c9bdca29592a94533a5e2759. Verified same blobs at published runtime. Qt tests for renderer, time parity, optional-property persistence and scoped Filled glow regression added but not run: no Qt SDK/Windows build here. No new measured Preview FPS, actual render screenshot or encode throughput claimed.

Windows checklist (Release; use copy of accepted project, no proxy deletion):
1. New Audio Waveform / Lines clip: 4 mirrored strokes, 2 colors, no filled region; watch bump motion through several cycles, compare desired shape (some phases naturally flatten or coincide).
2. Change 1/2 bumps, amplitude, point count, move/shape speed, lag 0 versus 0.12, both colors and neon strength. Confirm shared position/scale/opacity. At neon 0, base A shadow remains by specification.
3. Compare quiet/loud passage; pause, seek away/back and replay same timestamp. Shape must be time-driven, not jump randomly on seek.
4. Compare CPU and Hybrid Preview with short QSV Export at matching timestamps/resolutions, optionally 24/30/60 FPS. Allow small raster differences. Check smoothness at ordinary/high neon.
5. Save and reopen test project; check property restoration and old project loading; smoke-test Filled/Bars and ordinary transport. If a problem, capture timestamp, settings and Preview/Export images or log/profile.
6. Ask user for explicit Lines acceptance; only then close OPT-2 and plan OPT-3. No full repeat of previously accepted checks unless regression is found.

## Lines performance/Gradient follow-up (2026-12-02)

User confirms L1-L4/L6 PASS at e674dbb; L5 fails due to stutter and requests additional Gradient like Bars. New candidate d9a6b38c71df84d5622f7ecbdade83a992bc4e84, nine-file overlay https://github.com/Huytrhg/WaveformStudio/archive/d2050ef62879d19642b6dd4f5c47f27edc1f6246.zip on e674dbb, archive-only branch never merge. See OPT2_WAVEFORM_LINES_FAST_GLOW_GRADIENT.md. Alpha16 rolling Gaussian approximation, mirrored halo reuse and grow-only ROI scratch; optional Lines Color Mode Two Colors/Gradient shares existing palette. Bump geometry, FFT/level, transport/proxy and Filled blur blobs unchanged. 303411 standalone optimized and ASan/UBSan checks each; no Qt/Windows build or actual FPS measurement. Retest L5 and Gradient/halo, save/reopen and smoke-test other modes. Full OPT-2 open; OPT-3 not started. Accepted rollback d1e8163, partially accepted Lines geometry checkpoint e674dbb.

## Lines audio-reactive and lightweight sampling candidate (2026-12-02)

User reports d9a6b38 L5c/d/e PASS, L5a/b still stutter despite improvement, and bumps during near silence. Reference formula retains 0.35 floor at L=0. Candidate d43190b8389e768dd99eed1d5662ede487f7cfb0 deliberately replaces runtime Lines-only FFT level/history with 20ms stereo RMS activity, smooth -50..-12dBFS knee, finite interpolated release, zero-floor gain. Keep reference helpers and document unchanged, same bump shape/phase, Fast Glow/Gradient, transport and other modes. Skip unused legacy Lines envelope; keep shared raw bands. Lines Neon/speed displayed in x units and Preview-header Diagnostics adds audio/paint timings. 577843 pure C++ checks PASS each optimized and ASan/UBSan; Qt/Windows and real FPS pending. Overlay eleven-file delivery https://github.com/Huytrhg/WaveformStudio/archive/12ab967eb6258bb06a5f0a9274c1082c1206122b.zip on d9a6b38; never merge delivery-only tree. See OPT2_WAVEFORM_LINES_AUDIO_REACTIVE.md. Retest silence/music response, 1x/3x/5x neon, matching short export and diagnostics if stutter. OPT-2 remains open; accepted rollback d1e8163.
