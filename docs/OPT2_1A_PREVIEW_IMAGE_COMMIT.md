# OPT-2.1a: Preview image-commit handshake and cached-image recovery

Branch: feature/b4.3.3-gaussian-glow-filled
Previous commit: 52a03f609686355aa1f2cf8b1da4006656170c2a
Status: experimental fix awaiting Windows Qt 6.12.0 acceptance; OPT-2.1a is NOT closed.

## User evidence (2026-11-29)

The latest WFS-SEEK log showed `sink-frame-image-ready` and `imageFailures=0` for several paused seeks (3011, 6674, 11207, 14342, 2328 and 4408 ms). Yet Preview intermittently stayed at Loading. At first Timeline Preview activation target 0 ms, the gate accepted immediately with `imageCandidates=0` from a cached QVideoSink frame. These records prove the second independent frame.toImage preflight was insufficient, and they do not prove the widget had a committed image or had painted it.

## Scope

* MainWindow's embedded SpectrumDisplay now exposes a callback invoked only after the widget's existing QVideoFrame processing has actually assigned a non-null QImage to videoImage and scheduled update().
* MainWindow forwards a lightweight timelinePreviewImageCommitted(startUs,endUs,frameRate) signal, with no frame pixels or source path.
* TimelinePlayback's generation-aware seek gate observes the MainWindow image-commit signal instead of raw QVideoSink::videoFrameChanged and no longer independently converts/mappings frames on every seek candidate.
* At an unchanged paused source position, the gate may reuse an actual committed SpectrumDisplay QImage with matching PTS; it must not silently accept QVideoSink's cached frame before the widget has committed it.
* Initial Timeline activation: if source and target are unchanged but SpectrumDisplay has no image, it may safely adopt a matching, timestamped cached QVideoSink image directly into the preview widget. The same original 960x540 fast-scaling limit is applied and the image-commit signal then fires. No wrong-time or missing-PTS cached frame is adopted.
* Keep existing timeout, paused priming behavior, source/generation guards, D3D11 renderer implementation, animation logic and CPU/QSV exporter unchanged.
* Add WFS-PREVIEW logs on blank toggles and painted loading state, plus WFS-SEEK imageCommits / cachedCommits counters. No logging of file paths, frame pixels or user media content.

## Important limitations

A committed QImage followed by QWidget::update() does not prove successful GPU/D3D presentation. Logs distinguish whether Loading remains enabled or the widget fails to repaint; they do not prove a hardware driver issue. This is a narrowly-scoped experiment that must be reverted if Windows behavior regresses. The source gate tests cover metadata matching, but Qt Windows UI integration cannot be compiled in the current environment. No claim of OPT-2.1a acceptance yet.

## Runtime files

mainwindow.cpp, mainwindow.h, timelineplayback.cpp, timelineplayback.h. timelinepreviewseek.h is unchanged and still required by the existing source. No CMakeLists.txt change; mainwindow.h is in qt_add_executable and Qt MOC recognizes its added signal.

## Windows acceptance

1. Install the four changed runtime files (or apply the matching patch) from the exact same commit, Clean All -> Rebuild All Release.
2. Open original OPT-2.wfsproject and activate Timeline Preview while paused. Loading should disappear without Play, including at 0 ms.
3. Play to ~15 s, Pause; seek 0 -> 3 -> 7 -> 14 -> 0 s, not pressing Play. Verify correct scene without repeated Loading.
4. If it still fails, copy WFS-SEEK / WFS-PREVIEW lines from Qt Creator Application Output. Check whether "committed-preview-image-ready", "blank=false", and "paint loading=false" appear together. No screen recording needed.
5. Only after Preview passes, verify Play/Pause, Source Preview and one QSV Export smoke test. Do not repeat benchmarks.

No Qt/Windows build run by assistant; Git source/blob hashes and static checks are local verifications only.
