# OPT-2.1a follow-up: seek candidate acceptance after user regression report

Base: cdafa2746183bd26670f2d23dbfdafc878f40573
Status: Windows test required; OPT-2.1a NOT accepted.

## User observations

1. After Open Project, pressing Play moves video while the Timeline Playhead does not move; clicking Timeline before Play makes the Timeline Playhead move.
2. When pausing around 15 seconds and seeking, Loading Timeline Clip or Seeking Timeline frame sometimes persists; other seeks show the correct scene.

## Source-backed interpretation

ProjectController::applyDocument() explicitly restores the saved paused *Source Preview* after Open Project. MainWindow::togglePlayback() plays that source if the Timeline transport is not active and the player has a source. Clicking Timeline activates Timeline Preview, which alone advances the Timeline Playhead. This is current behavior, not a proven seek regression. To test Timeline Playhead, enable Timeline Preview first; do not silently rewrite the documented Open Project/Source Preview policy.

The strict seek frame gate previously required targetMs to be inside the received frame PTS interval. Some decoder backends may deliver the immediate *next* frame after a seek; the prior gate rejected this forever while that frame was displayed. This is a candidate cause of the reported intermittent waiting, not a confirmed diagnosis of every stall.

## Scoped change

- Preserve frameCovers() for the normal exact-match path.
- Allow a frame received after issuing the seek when its start PTS is strictly later than the request by no more than one frame interval plus 2ms rounding allowance, capped at 50ms. Never grant this relaxation to the cached pre-seek candidate or stale generations.
- Keep source identity checks, player-position proximity, timeouts, paused-seek priming and Cancel unchanged.
- Do not alter Source Preview, native D3D11 presentation, export/encoding, audio mixing, project schema or timeline settings.

Files: timelinepreviewseek.h (runtime) and tests/previewseek/test_previewseek.cpp (repository test only). No CMakeLists.txt change is necessary because timelineplayback.h includes the header.

## Checks

Local C++17 test binary built with -Wall -Wextra -Werror -pedantic: 2056 checks PASS. ASan/UBSan: 2056 PASS. CMake/CTest: 1/1 PASS.
Git blob hashes of published runtime/test bytes match the locally tested bytes.
No Windows/Qt application build or real Windows media runtime test was possible in this environment.

## What the user should test next

1. Open Project, explicitly enable Timeline Preview (not Source Preview). Test Playhead movement with Play.
2. Pause near 15 seconds. Seek 0 -> 8 -> 15 -> 0 without pressing Play; wait several seconds per destination. Observe whether the image appears without intervention and whether it is correct.
3. Test fast scrubbing, repeated same-position seek and Play/Pause. If a Loading/Seeking prompt remains over 15 seconds, report the status bar text/console last-frame PTS.
4. Only if the seek tests pass, export once with Intel QSV as a regression smoke test.

This is a narrow corrective experiment; do not claim OPT-2.1a complete before user confirmation. If the earlier seek version has regressed on Windows, revert this header to cdafa27, or restore the known pre-OPT-2 baseline as needed; do not touch the accepted OPT-1 transport hotfix.
