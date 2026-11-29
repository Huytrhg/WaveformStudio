# OPT-2.1a rollback after repeated Windows seek regressions (2026-11-29)

**Status: experimental OPT-2.1a seek patches rejected / not accepted.**
Base of rollback: 3d1e3e8a963c4049755a2828a4352ae1d26f0467.
Working branch: feature/b4.3.3-gaussian-glow-filled.

## Evidence

User reported paused Timeline seek sometimes stuck displaying `Loading Timeline Clip` or `Seeking Timeline frame` and would not show a frame until Play. After the revised paused-priming and seek-candidate patch, the problem persisted even after Qt Creator Clean/Rebuild. The user also reported Playhead not moving after Open Project and ordinary Play, but clicking Timeline first made the playhead advance.

## Determination

The frame-PTS gate / paused QMediaPlayer priming added in OPT-2.1a was not validated as compatible with the user's Qt 6.12.0 Windows playback backend. The sequential heuristics did not resolve the observed stall; **do not claim their test-harness success proves runtime correctness**.

The Playhead behavior is separately explained by Source Preview vs Timeline Preview: ProjectController::applyDocument() restores the paused Source Preview; MainWindow::togglePlayback() plays the Source Preview while the Timeline transport is inactive. Enter Timeline Preview to test Timeline Playhead movement. This is existing behavior, not a proven regression in the seek frame gate.

## Recovery action

Restore `timelineplayback.cpp` (Git blob `05f3b69bd49f24af813ae533b9c896b5a32511e6`) and `timelineplayback.h` (Git blob `0fb836d32fedfcba24c3c67b65ab964d6dcb5abf`) byte-for-byte from user-tested baseline commit `e4209b79a4030844fecc4ea335575710cfa3a37f`. No force-push; keep history of the unsuccessful experiments. The experimental `timelinepreviewseek.h` and standalone test remain tracked as unreferenced development artifacts, not runtime dependencies. `timelineplayback.h` no longer includes that header.

This **removes the new indefinite gate/wait behavior**, but it deliberately also loses its stale-frame protection. The baseline's intermittent transient previously displayed scene may recur. Do not claim the original seek problem is fully solved.

No changes to Export, TCP transport, GPU Preview, media conversion, audio, project schema, or CMake configuration. OPT-1 accepted baseline remains intact.

## Check and next step

Only runtime files to overlay are `timelineplayback.cpp` and `timelineplayback.h`. On Windows, Clean/Rebuild Release, open the same original project, explicitly enable Timeline Preview, play 15 s, pause, seek to 0/8/15 s and verify no indefinite Loading/Seeking. Do not record the screen or repeat CPU/QSV benchmarks for this rollback.

After stable playback is re-established, investigate backend evidence with **read-only diagnostics first**: QMediaPlayer state/status/position, seek target, QVideoSink frame availability, frame startTime/endTime, and callback cadence on Windows. Build a targeted frame-delivery model from those traces instead of making further unvalidated frame-PTS heuristics.

Local tests for this rollback: exact Git blob SHA equality of both restored source files. No Qt/Windows build or dynamic runtime test was possible here. This is not OPT-2.1a acceptance.
