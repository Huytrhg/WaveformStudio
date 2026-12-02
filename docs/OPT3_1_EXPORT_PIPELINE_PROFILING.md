# OPT-3.1 — Export Pipeline Profiling

Date: 2026-12-02 (Asia/Ho_Chi_Minh)
Accepted baseline: 21fdc737949b5858b50c8af249cdece405c18217
Candidate runtime: b59c3db0304312400e7db6594b683807705d1cd9
Delivery commit: 7f05ed5765c354c1767ca44ce95175ce567afd4b
Status: user authorized OPT-3.1; instrumentation implemented; Windows benchmark and acceptance pending.

## Source audit

Read exact baseline source, not only historical metrics.
- timelineexport.cpp: probe sources, decode audio to temporary PCM, mix at stereo 48kHz, then launch FFmpeg decoder per frame-bearing video-plan segment. Software decode, one thread requested, CFR fps/scale/setsar filter, fitted RGBA, bounded local TCP to worker. Native/tail recovery and held-frame policy unchanged.
- timelineexportframes.h: active effect snapshots/animation and shared audio history, optional opaque direct-frame bypass, CPU QImage RGBA8888/QPainter composite. Video transform and overlays in existing order; Spectrum layer state and paint for modes 0..4. No GPU compositor invocation on this Timeline path.
- timelineexportprocess.h: decoder TCP buffer 256 KiB, raw frame read, existing QProcess encoder stdin with waitForBytesWritten and backpressure. FFmpeg uses libx264 yuv420p or h264_qsv nv12 request. RGBA input conversion and hardware transfer/encode are internal to FFmpeg; no direct GPU timing or VRAM-copy counter exposed here. Legacy source export separate in mainwindow.cpp / spectrumexportframes.h, not changed by this phase.
- Existing output verification and staged QSaveFile preserve destination on failure/cancel. No command flags, timeouts, output validation thresholds, fallback or renderer changes.

Historical accepted OPT-1 report at fb9ed01 (docs/OPT1_ACCEPTANCE_2026-11-29.md), 855 frames 1920x1080@30: QSV total44.12s,19.38fps,0.65x; decode/read17.830ms,FFT/read1.595ms,compose22.595ms,encoder pipe6.600ms,0 direct,4 held. CPU medium44.61s,veryfast44.62s. These are not fresh 21fdc73 measurements. A 1080p RGBA frame is 8294400 bytes; 855 such frames imply encoder payload7091712000 bytes (~6.60GiB), independent of actual encoded file size or simultaneous memory. Fitted decoder frames and tail recovery can change decoder payload.

## Instrumentation

New timelineexportprofile.h: per-worker Recorder, scoped monotonic wall time, inclusive total and exclusive self (subtract measured immediate children), call count, max, 1ms bounded histograms 0..127ms plus >=128ms overflow. P95 is nearest-rank upper bucket bound per invocation, not exact percentile or display latency; no samples omitted from report except stages with zero calls. Fixed storage ~38KiB, no per-frame allocations/logs for the recorder. Explicit scope completion before sibling stages; disabled pointer leaves Qt fixture/default usage unchanged. Clock/profiling overhead not calibrated on Windows. Preserve old OPT-1 totals and averages for continuity; new scopes add small measurement overhead and use explicit boundaries.

Stages:
- Render, Frame, encoder-start, decoder-start/finish, frame-input, decoder-read including recovery; decoder-connect-wait, decoder-read-wait (Qt waitForReadyRead), decoder-socket-read (Qt read call), not subprocess decode execution.
- current-bands, mixed-pcm-read (including seek/read/pad), fft for all invocations including history requested from composer, lines-activity (nested PCM reads), effect-state (animated snapshots, overlay envelopes and video settings), spectrum-state (layer preparation).
- compose, canvas-setup, video-draw (transforms), bokeh, rain, particles, exposure, edge-glow, individual spectrum-bars/lines/circular/filled/dancing/other, painter-end.
- encoder-send incl stride/payload bookkeeping, encoder-write (QProcess write), encoder-pipe-wait (waitForBytesWritten), encoder-drain, output-verify. Existing probe/audio decode/mix/save timings retained in old summary.
- Frame includes worker loop plus nested work and frame-local destruction; excludes regular segment decoder launch and segment-end finish and initial encoder startup. Recovery can occur inside a frame. Render includes both. Total rows overlap by nesting; self rows partition the measured roots. Compare totals for sibling stages only, or use self for additive attribution. Encoder and decoder processes run concurrently; wall wait includes scheduling/producer-consumer behavior. This does not isolate pure codec, GPU execution, driver upload/download or memory bus bandwidth.
- Count frame-bearing segments/gaps, regular/recovery decoder launches, source-bearing and gap output frames, actual successful complete raw decoder frames/bytes (including recovery, not held frame duplication), successful encoder RGBA bytes, mixed PCM file reads/actual bytes before padding, final MP4 bytes. No extra reads or changes to PCM selection. Direct and held counts from original report. Per-source metadata from existing probe (codec, original size, pixel format, avg rate, fitted size), per-source output/raw frame counts, raw bytes, mean input/compose/send. Top 12 sources by accumulated frame-input time, no file paths in added profile. IDs local to run. Aggregate source count, source/raw sums, frame/compose/send calls, encoder bytes, PCM calls and nested self conservation checked; Profile accounting PASS or CHECK COUNTERS is diagnostic only, not new export failure condition.
- Detailed text in success dialog, Copy profile button copies whole existing + new report. Failure/cancel UX unchanged; detailed report only successful exports. Source export not instrumented in this step.

## Executed verification

Standalone C++17 g++ -O2 -Wall -Wextra -Werror -pedantic: PASS 30011.
Separate -O1 -g same warnings -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie: PASS 30011.
Deterministic fake-clock tests: nested inclusive/exclusive partition, disabled scopes, idempotent finish, exception unwind, return values, histogram rank/overflow, spectrum stage mapping, 10000 randomized timing trees. Exact tested blobs:
timelineexportprofile.h 05114a5fae5f144631bd972b131bfd31b0076849
tests/project/test_export_profile.cpp 06fbc2517f7e2a6daf2585366e5b0d651263871e.
Qt regression tests added: same composer with/without recorder for five spectrum modes (pixel comparisons, counters), direct-frame borrowed bytes, black gap and canvas count, and fragmented decoder transport fixture with optional recorder and accounting. Not executed: Qt SDK and Windows environment unavailable here. Source diff reviewed, exact changes verified against baseline and CMake source list; no actual new export FPS, GPU timing, or independent Windows build claim.

## Delivery

https://github.com/Huytrhg/WaveformStudio/archive/7f05ed5765c354c1767ca44ce95175ce567afd4b.zip
Delivery-only branch delivery/opt3.1-export-profile-b59c3db, download only, never merge. Five exact runtime/build files: CMakeLists.txt, timelineexport.cpp, timelineexportframes.h, timelineexportprocess.h, timelineexportprofile.h (new).
Four development-only test files excluded: tests/exportio/test_export_process.cpp, tests/project/CMakeLists.txt, tests/project/test_export_profile.cpp, tests/project/tst_timeline_export_frames.cpp. Git tree/blob verified, binary ZIP not independently downloaded.
Overlay on 21fdc73; Run CMake -> Clean Project -> Rebuild Project (Release). Preserve proxy caches. Accepted rollback 21fdc73.

## Windows benchmark (initial baseline)

Use same representative short project (~20–30 seconds or existing 855-frame project), same original source media, same output duration, 1920x1080,30fps,Balanced23, Release. Keep other machine workload and destination drive comparable. Use distinct output files. Use Timeline Export, not legacy source export.
A: QSV, disable Spectrum/Overlay tracks on a test copy (retain source sequence, audio and duration). Record any active video animation; a direct-frame count of zero is legitimate if direct eligibility not met.
B: QSV, restore the representative effects (include typical Lines/Filled/Glow if used), same timeline/settings. Record which effects enabled.
C: CPU H.264 Very fast, exact B workload. Optional Medium and 720p QSV if useful. Do not change quality/track layout between B/C. Copy full profile for each successful run, label A/B/C. No repeated warmup requirement unless variance is apparent. If possible repeat B to assess variability. Windows Task Manager GPU engine utilization optional, not a substitute for profile.
Check output plays, expected resolution/frame count/duration and A/V/effects; compare same-time visual results B/C without demanding bit-exact H.264. Cancel a separate test export and confirm destination preserved, then export again. Prior OPT-2 results retained; no need full repeated historical tests.
OPT-3.1 exit: build succeeds, all requested benchmark runs valid, accounting PASS and report supports bottleneck diagnosis, Cancel/safe save regression smoke. Review measured compose/state/read/send and resolution/encoder differences; choose OPT-3.2 target from evidence. Do not claim hardware acceleration before implementation and measurement. No required speedup for profiling phase. User acceptance needed before proceeding.
