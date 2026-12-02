# OPT-2 — Waveform Lines Audio Reactive & Lightweight Sampling

Date: 2026-12-02 (Asia/Ho_Chi_Minh)
Accepted rollback: d1e8163577b8be8acd895c2cd413196ba757cfe3
Base Lines runtime: d9a6b38c71df84d5622f7ecbdade83a992bc4e84
Candidate runtime: d43190b8389e768dd99eed1d5662ede487f7cfb0
Delivery-only commit: 12ab967eb6258bb06a5f0a9274c1082c1206122b
Status: Windows Release retest pending; Lines not accepted, OPT-2 open, OPT-3 not started.

## Evidence and scope

User confirms L5c (Gradient), L5d (QSV Preview/Export correspondence), L5e (persistence and Bars/Filled smoke) PASS at d9a6b38. L5a/b still not accepted: improved but visible stutter. User clarifies actual control is Lines Neon, not Neon Strength, and reports that nearly silent passages still have bumps. Preserve prior accepted geometry/motion and Gradient, but re-open audio response and L5 performance. No new Windows FPS, audio measurements or full diagnostics were supplied. The source-level costs below are hypotheses about contribution to stutter, not measured Windows root cause.

Original root Waveform Lines Doc.md sections 2/5/6 explicitly define L from averaged FFT bins with smoothing 0.82, amplitude and energy factor 0.35+1.1*L. At L=0, amplitude multiplier is still 0.35. The prior runtime correctly implements that reference, but the user's revised desired silence behavior requires changing it. Prior Lines LevelBank reconstructed up to 151 smoothed 2048-point FFT windows on cold seek and visited all history per call; shared legacy 64-band envelope evaluated too despite its results not shaping Lines. Keep original mathematical reference helpers and tests available; do not silently edit original reference.

## Implementation decisions

- New spectrumlinesresponse.h ActivityBank: actual mixed stereo PCM energy, 20ms windows, clip-anchored 50Hz sample grid, normalized RMS dBFS with smoothstep knee -50..-12 dBFS. Below floor, zero. Full response at -12dBFS and above. Average both channel powers, not mono cancellation; zero-pad partial source-end windows. Source mode uses decoded float stereo at source analyzer's rate (44100 typically), timeline preview/export use mixed signed little-endian 16-bit stereo at 48000. A missing current window returns 0. Source PCM window starts at sample time, not previous centered FFT convention. Thus response can reflect energy within a 20ms window, not sample-accurate onset detection.
- Deterministic envelope: maximum of current and four preceding grid windows weighted 1,.65,.4,.18,.06; interpolate previous to current envelope with sub-tick time. At most six raw windows per lookup (including prior envelope); after a sustained silent interval of roughly 100-120ms, exactly zero. First clip tick uses current envelope. This is finite loudness/release, not beat/onset detection. Phase still depends on t; Phase Lag still shifts contour B by t+lag. No new user-facing threshold or sensitivity control; thresholds chosen for this candidate and require musical feedback. Points no longer affects amplitude measurement, only curve sampling.
- Fixed direct-mapped 128-entry scalar sample cache. Hash collisions may increase short reads but not change values or exceed six-window bound. Invalidate on same audio source/region/PCM readiness events as prior LevelBank. Timing and raw-read counts tracked per bank. Missing audio/no regions use zero, not original 0.05 fallback. No new worker or unbounded cache.
- spectrumlinespolicy.h optional audioReactive argument, false for original reference calls, true for application renderer. Reactive amplitude/energy factor (0.35+1.1)*activity, zero floor, exact full-level multiplier of old reference. Same seeded bump centers, Gaussian sigma, envelopes, phase shift, geometry, bright/neon equation and paint order. At silence all four paths collapse to baseline and glowBoost=1; the original base A shadow remains, not a completely hidden line. No user UI selector for old FFT response; rollback via old runtime if desired.
- Timeline Lines layer bypasses unused legacy envelope evaluation and Peak Hold, keeps shared raw 64-band grid sample for legacy presence/background/overlay routes. Other modes/overlays retain their existing FFT and state processing. Source preview/export still obtain legacy bands where existing paths need them; do not claim all FFT removed. No transport timing, proxy, encoder or audio mixer changes beyond Lines-specific sampler and callback.
- Source and timeline preview/export use same activity and geometry mapping. Timeline uses actual mixed PCM; source uses the existing analyzer's decoded float PCM and current source timing. Device sampling, audio readiness and raster differences can still cause Preview/Export differences; no universal parity or measured playback speed claim. Existing source 50ms timer and timeline transport cadence unchanged.
- Main properties sliders show actual Move/Shape speed and Lines Neon multiplier (1.0x instead of stored 10) and phase lag seconds. Same integer keys/ranges/defaults, no migration. Add Lines PCM activity (calls, raw windows, last reads/level/time) and Lines paint (calls,last/mean/max) to the Preview-header Diagnostics dialog, not Help's device-only Direct3D dialog. Paint statistics are GUI-thread calls, including snapshot draws and potentially another SpectrumDisplay, not physical display FPS; reset on existing render-stat resets. Activity stats reset on audio/region reset. If no audio regions, no activity samples counted. No per-frame log flood.

## Verification

Pure C++17 -O2 -Wall -Wextra -Werror -pedantic and ASan/UBSan (-O1 -g same warnings -fno-omit-frame-pointer -no-pie): 577843 checks PASS in each. Silence/quiet PCM, normalized gain, opposite phase stereo, partial end padding, monotonic knee, finite release/interpolation, clip-start anchor, missing PCM, six-window cold limit, warm same-tick cache, 20000 randomized seek/cache comparisons, 24/30/60 visit-order parity, original reference sample height/energy, 500 randomized geometry cases verifying exact baseline at silence and same full-level reference geometry. No actual Windows render or integrated Qt build. Prior reference test suite not rerun in full; unchanged FFT reference header and original numeric helper path retained. Qt renderer test added for flat silence across time, loud vs flat, and one shared raw FFT sample rather than legacy envelope history. Qt tests not executed due to unavailable Qt SDK. No FPS or export throughput measured in this turn.

Tested exact blobs:
- spectrumlinesresponse.h 68cc8c7c1641ac90c71dbfe7418f8677459b1583
- spectrumlinespolicy.h 6f158e61b97a3161469778a52c3fb5a333eabf18
- tests/project/test_lines_response.cpp 7272660be46e818432cd554da90f39a423cd14b2

Verified untouched blobs: spectrumlinesaudio.h, spectrumlinesblur.h, spectrumlinespainter.h, spectrumglowblur.h, timelineplayback.cpp, timelinepreloader.cpp, timelineproxystore.cpp, timelineexportframes.h, spectrumexportframes.h, effectprojectstate.h, effectclipeditor.h, timelinevisualsettings.h, Waveform Lines Doc.md. The new activity behavior deliberately differs from the original FFT specification; reference file unchanged.

## Delivery and Windows validation

https://github.com/Huytrhg/WaveformStudio/archive/12ab967eb6258bb06a5f0a9274c1082c1206122b.zip
Delivery-only branch delivery/opt2-lines-reactive-d43190b; download only, never merge. Eleven exact runtime/build files verified against candidate tree:
CMakeLists.txt, mainwindow.cpp, spectrumanalyzer.cpp, spectrumanalyzer.h, spectrumlinespolicy.h, spectrumlinesresponse.h (new), spectrumrenderer.h, timelineaudio.cpp, timelineaudio.h, timelineexport.cpp, timelinespectrumframes.h.
Dev-only tests/project/CMakeLists.txt, test_lines_response.cpp, tst_timeline_export_frames.cpp excluded. ZIP binary not independently downloaded. Overlay on d9a6b38; Run CMake -> Clean Project -> Rebuild Project (Release). Keep valid proxies. No new property keys.

1. Use same project/preview size as previous stutter. Play quiet/loud transitions and sustained silence, compare bump flattening and response. A brief release tail is intentional. If strong music feels too saturated or quiet passages still overreact, send time and sample activity diagnostics; threshold choice is a tunable design decision.
2. Two Colors, Lines Neon displayed 1.0x, then 3.0x/5.0x. Observe actual video/curve smoothness. Compare at same Preview size and same effects. If stutter persists, use Preview header Diagnostics -> Copy all diagnostics, preferably after 10-15s representative playback. Include measured paint rate, whole paint, Qt Spectrum, Lines PCM activity and Lines paint statistics, video callback/PTS context. Report whether video itself or only curve stutters, and whether Source or Timeline. Do not retune more blindly.
3. One short QSV export with quiet/loud/quiet passage; compare same timeline time, check Two Colors/Gradient and silence. Prior L5c/d/e accepted on d9a6b38, not a guarantee of parity after new audio mapping. No full historical checklist rerun; save/reopen and Bars/Filled smoke only if regression suspected.

Do not close OPT-2 until user accepts Lines audio response and actual playback performance. Preserve accepted rollback d1e8163 and prior Lines checkpoint d9a6b38.
