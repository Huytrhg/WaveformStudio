# OPT-2.1a: image-convertibility gate for paused seek

Branch: feature/b4.3.3-gaussian-glow-filled
Base: 606db66e9c4953924b378d397eec073a0b4725fc
Status: awaiting Windows acceptance; not an OPT-2.1a completion.

## Evidence
In user logs, seek requests to 6985, 11548, 16453, 6674, 2980, 1055 and 7606 ms received matching valid QVideoFrame timestamps and logged sink-frame-accepted in ~51-125 ms. But Preview sometimes still displayed Loading. Thus source seek and sink frame PTS alone do not prove image readiness. SpectrumDisplay::videoFrameChanged converts frame.toImage() and returns on null image; the previous Timeline seek gate had not checked that conversion step. The logs do not prove that image conversion failed, and there may still be a later renderer/presentation problem.

## Change
- Before a matching seek frame can satisfy WfsPreviewSeek::Gate, check frame.toImage().isNull() in the QVideoSink observer in timelineplayback.cpp. Inspect candidate frames only: PTS covering the requested time, the immediate next frame within the existing bounded gate, or missing-PTS backend frames. The source renderer still independently converts the same frame, so this is a **convertibility preflight**, NOT proof that SpectrumDisplay presented the frame.
- Apply the same validation to cached frames used for an unchanged paused position.
- Log WFS-SEEK frame-image-conversion-failed with no source path when candidate conversion fails, and include imageCandidates and imageFailures in existing diagnostics.
- Rename successful trace to sink-frame-image-ready to distinguish it from the previous valid-QVideoFrame-only acceptance.
- Keep original 15-second failure timeout; never hide Loading simply because QMediaPlayer position matches.
- No changes to the native GPU renderer, visual effects, Audio, TCP transport, export/encoder, MainWindow pixel conversion, CMake or project schema. A second frame-to-image preflight only occurs during Waiting for candidate seek frames, not every playing frame.

## Limitations
This experiment does **not** directly observe SpectrumDisplay's committed QImage or D3D11 presentation. If successful conversion preflight passes but Loading still remains, the next targeted investigation must instrument the actual image commit/overlay state in MainWindow. On a GPU-backed source, the additional preflight mapping during seeks may add latency; do not claim performance parity. It may also reveal a backend that supplies valid frames but cannot map them to QImage. Keep as provisional until Windows feedback.

## Files
Runtime ZIP: timelineplayback.cpp, timelineplayback.h only. timelinepreviewseek.h remains unchanged in the preceding delivery and is required as a build dependency; users installing cumulatively already have it. All docs stay on GitHub.

## Validation
- Blob SHA of runtime files verified against locally staged overlay.
- Existing C++17 Gate standalone tests remain unchanged (pure C++ headers, no Qt).
- Static source checks confirm only Waiting seek callbacks perform candidate conversion and that success requires imageReady.
- Windows Qt 6.12.0, real GPU conversion and export not tested here.

## One Windows smoke test
Back up source, overwrite 2 runtime files, Clean/Rebuild Release. Enable Timeline Preview, pause and seek 0 -> 8 -> 15 -> 0 s without Play. If Loading persists, copy ~30-60 WFS-SEEK lines containing imageCandidates/imageFailures, frame-image-conversion-failed and sink-frame-image-ready. If Preview succeeds, check Play/Pause and QSV export once. No screen recording necessary.
