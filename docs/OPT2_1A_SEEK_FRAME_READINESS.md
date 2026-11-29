# OPT-2.1a - Timeline seek frame readiness

Status: implementation delivered for Windows validation, not accepted yet.
Base: e4209b79a4030844fecc4ea335575710cfa3a37f.
Branch: feature/b4.3.3-gaussian-glow-filled.

## Scope and reason for doing this first

The supplied baseline review found a new Playhead at zero while Preview still
showed a scene near 15.8 seconds. Frame alignment must be reliable enough to
compare the Spectrum response. This first small implementation addresses the
seek handoff, not the complete OPT-2 consistency work. Shared Spectrum sampling,
smoothing, per-clip state, Peak Hold, overlays and color matching remain pending.

## Runtime changes

- Request the blank/loading Preview path immediately on an actual seek, before
  the 45-ms coalescing timer. Keep Spectrum bands empty while the seek timer or
  media wait is active so a refresh cannot reveal the cached old scene.
- Continue using the existing QMediaPlayer/QVideoSink and native GPU renderer.
  Listen to frame metadata only while a seek is pending. No frame mapping,
  extra image conversion, copying, readback or new rendering thread is added.
- Do not leave Waiting merely because player position is close to the target.
  Require a valid received frame whose PTS/end interval covers the source-time
  target (2-ms rounding allowance), plus the existing 100-ms player-position
  tolerance. When end time is absent, infer a frame interval from reported FPS;
  a missing/invalid FPS uses 30 fps as a documented fallback.
- Cancel/disconnect the old observer on new requests, gaps, mode exit and seek
  completion. A monotonically changing request token ignores queued callbacks
  from old observers. Also check the expected player source URL.
- Retain the unchanged-position cached-frame case and make a seek to the
  currently displayed Timeline position a pause/no-op. This avoids waiting for
  a callback that some backends do not emit for an unchanged position.
- For frames without PTS, use a weaker explicit compatibility fallback: a frame
  received after issuing the seek, or an available frame when no position change
  was needed. The console logs that fallback. It is not timestamp validation.
- Keep the 15-second load/seek timeout; on failure report target time and last
  received PTS in the status bar and Qt console rather than wait indefinitely.

The observer confirms receipt of a frame, not successful QImage conversion or
actual GPU presentation. Backend source timestamps, unusual VFR/low-frame-rate
media and audio-only video tails still need Windows coverage. A short loading
placeholder is expected and is preferable to presenting a known old frame as
if it belonged to the new time. The seek decoder itself is not accelerated.

## Files to install

Replace timelineplayback.cpp and timelineplayback.h. Add timelinepreviewseek.h
beside them. The new header is directly included by timelineplayback.h; no new
Qt module or root CMake edit is needed. Rebuild the existing Qt Release target.
Do not replace the project with this overlay ZIP.

Additional repository files: this document, the updated optimization roadmap,
and tests/previewseek/CMakeLists.txt plus test_previewseek.cpp. No personal
media, project file or extracted screenshot is committed.

## Checks actually performed

- Local base timelineplayback.cpp/.h Git blob hashes match the pinned GitHub
  versions before editing.
- Standalone policy test built with GCC 14.2, C++17, CMake Release; CTest passed
  1/1 executable. It checks 43 conditions plus 1,000 rapid-seek iterations with
  two assertions each (2,043 successful checks total).
- The same test passed with -Wall -Wextra -Werror -pedantic and AddressSanitizer
  plus UndefinedBehaviorSanitizer. No sanitizer error was reported.
- Coverage includes old-scene rejection, late request generations, invalid
  frames, unchanged position, timestamp-less fallback, source-time targets,
  explicit VFR end times, fractional FPS, invalid FPS and large integer times.
- Reviewed the integration diff: no edits to exporter, bounded TCP transport,
  FFT, audio mix, effects rendering, D3D11 code or project serialization.

Qt 6 development libraries are not installed in the execution environment.
The Qt application and Windows/QSV runtime have NOT been built or run here.
Policy tests do not substitute for those integration checks. No claim is made
that Spectrum amplitudes now match or that OPT-2 is complete.

## Windows acceptance requested for this patch

Use the existing OPT-2.wfsproject and original media already on the user's PC.
Keep the same Preview renderer/settings. Do not import QSV.mp4 as the source.

1. Build Release. Play to about 15 seconds, pause, seek to zero, then play again.
   Confirm the correct opening scene appears after loading and replay starts.
2. While paused, seek 0 -> 8 -> 15 -> 0 seconds and repeat rapidly. Also click
   the same paused position again. Check no persistent old scene, stuck loading,
   unexpected playback, or lost frame. Test near the end of the clip as well.
3. Confirm pause/resume and returning to Source Preview still work. Export once
   with the previously successful QSV settings as a regression check.

Report build success/failure; correct or stale scene after seek; stuck-loading
or console timeout/fallback messages; pause/replay result; and QSV result.
A new screen recording is needed only if behavior differs or a problem persists.
Do not repeat all three encoder performance benchmarks for this small patch.

If this patch introduces a regression, restore timelineplayback.cpp/.h from the
base commit and remove timelinepreviewseek.h. The export hotfix stays intact.
Accept or revise this step after Windows feedback before combining it with the
shared Spectrum timing/state implementation.

## API references checked

Qt QVideoFrame documents startTime/endTime in microseconds and unknown values;
QMediaPlayer position is milliseconds; QVideoSink provides videoFrameChanged.
https://doc.qt.io/qt-6/qvideoframe.html
https://doc.qt.io/qt-6/qmediaplayer.html
https://doc.qt.io/qt-6/qvideosink.html
