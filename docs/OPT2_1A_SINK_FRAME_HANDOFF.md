# OPT-2.1a: synchronize Timeline loading with QVideoSink frame delivery

Date: 2026-11-29
Base commit: aed3ccfef2969c919e8fce44320c0f2b1b2e9397
Status: Windows regression test required. OPT-2.1a is NOT accepted.

## Evidence

In the user's Qt Creator WFS-SEEK log, QMediaPlayer position changes and the old code emits "frame-position-accepted" in roughly 5-20 ms. No actual source frame timestamp is demonstrated at those acceptance points. Qt mediaStatus often equals 5 (StalledMedia) around paused seeks. Rapid scrub produces repeated seek requests, including identical zero-position requests. The user reports a brief image followed by a Loading placeholder.

This does not conclusively establish whether the backend publishes/decodes the requested frame or whether the image conversion succeeds. Do not claim that a successful position change proves that the renderer has the right pixels.

## Patch (runtime files only)

* timelineplayback.cpp/.h use the existing timelinepreviewseek.h Gate to observe QVideoSink::videoFrameChanged during Waiting, with generation/source guards.
* Require a valid, time-near matching frame from the sink (including an allowed next-frame rounding case). Player position alone can no longer finish Waiting. When the exact source time was already displayed, reusing the video sink's cached frame is permitted by the gate.
* A paused seek with no frame after 250ms briefly starts QMediaPlayer to encourage video-frame delivery, while Timeline's running_ flag remains false and Timeline audio stays suspended. On success, pause QMediaPlayer before unveiling the scene.
* Accept StalledMedia as sufficient to *attempt* seeking if duration and hasVideo metadata are known; StalledMedia alone never completes the seek.
* Ignore repeated seek requests at the same Timeline position while already Waiting/Media; avoid repeatedly clearing the video or re-entering Waiting for an unchanged target.
* Retain diagnostic WFS-SEEK output, and explicitly log "sink-frame-accepted" only after the Gate confirms a matching frame. Keep the 15-second failure timeout. No renderer internals, D3D11, audio mixer, export, or bounded decoder transport changes.

## Scope and uncertainty

The video sink callback indicates a received frame, not a successful QImage conversion or physical GPU presentation. Existing SpectrumDisplay frame conversion and renderers are unchanged. If the Qt FFmpeg backend fails to deliver frame callbacks while paused and while primed, the seek still times out; this patch does not fake success. This staged implementation must be validated on Windows and should be reverted if it introduces a new stall.

The runtime package includes timelineplayback.cpp, timelineplayback.h, and their required dependency timelinepreviewseek.h (already tracked in GitHub; header included to avoid missing-file build problems). Tests/docs do not ship in the user's ZIP. No CMakeLists.txt edit is required because the header is included by timelineplayback.h.

## Verification

* Runtime file Git blob SHAs checked against the locally staged files before GitHub publication.
* The existing standalone Gate policy ran under Linux C++17 with -Wall -Wextra -Werror -pedantic; direct smoke assertions passed (position-only rejected, 0ms matching frame accepted, 30fps next-frame accepted, 15.8s stale frame rejected).
* Full Qt6/Windows project build and interactive GPU/paused-seek integration unavailable in this environment. Not an accepted fix.

## Windows test

1. Back up source files, install three runtime files, Clean/Rebuild Release. If compile fails, send the first compiler error.
2. Open the original project and enable Timeline Preview. Without recording the screen, allow Loading to finish. If it stalls for more than 15 seconds, copy relevant WFS-SEEK lines.
3. Play to 15 seconds, Pause, seek 0 -> 8 -> 15 -> 0 seconds. Do not press Play after each seek. A correct frame should appear and Timeline remain paused.
4. Seek rapidly, including repeated 0 and same-position clicks. Verify no repeated Loading flicker or stale scene.
5. If Preview passes, Play/Pause, return to Source Preview, and export once with QSV as a smoke test (do not rerun all three benchmarks).

Only after the Windows feedback should this step be accepted or revised. OPT-2.1b Spectrum timing remains pending.
