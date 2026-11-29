# OPT-2.1a follow-up: paused-seek frame priming

Base commit: ee0d223782261336ea1caf242688db0a6a46de43
Branch: feature/b4.3.3-gaussian-glow-filled
Status: awaiting Windows/Qt acceptance; OPT-2.1a is not closed.

## User observation

When seeking while Timeline is paused, Loading Timeline Clip / Seeking Timeline frame can remain visible until Play is pressed. On Play, the correct scene appears. This points to a seek-frame delivery condition not being met while paused, but does not prove whether the Qt backend is withholding video frames, frame PTS is mismatched, or position updates lag.

## Implementation

* Preserve the existing generation-aware frame-PTS gate and blank/loading state. No old video is accepted just because the playhead moves.
* When a seek has been issued but has no validated frame after a 250 ms grace period while paused, briefly invoke QMediaPlayer::play() so the Qt backend can produce a frame. Keep Timeline's running_ false, Timeline audio suspended, and UI time fixed.
* Once a matching frame is delivered, pause QMediaPlayer again before exposing the new scene. Trigger checking promptly after the relevant frame callback, not only on the periodic 20-ms timer.
* Pressing Play during Waiting now starts the backend explicitly. New seeks and mode exit cancel the temporary priming state; explicit Pause arms a new grace interval.
* Keep the 15-second timeout and visible error if a usable frame never arrives. Do not use an arbitrary timeout as success; do not replace the PTS gate with player position alone.

No changes to D3D11 rendering, audio mixer, CPU/QSV exporter, bounded TCP decoder transport or project schema. This is a seek-handshake experiment, not a guarantee of precise frame timing for every media backend.

## Files

Replace timelineplayback.cpp, timelineplayback.h and timelinepreviewseek.h. Update tests/previewseek/test_previewseek.cpp if keeping tests. This documentation is new. These files keep their root-relative positions in the overlay ZIP.

## Checks performed

* Git blob SHAs of the source inputs matched the previous GitHub commit.
* Linux standalone policy test: CMake/CTest 1/1 passed (2,048 checks).
* Same standalone test built with -Wall -Wextra -Werror -pedantic and ASan/UBSan: 2,048 checks passed.
* Git blob SHAs of four modified source/test files match the locally tested bytes.
* Qt desktop build and Windows integration were not possible in this environment; QSV/Cancel were not run again here.

## Windows acceptance (do not screen-record unless a failure recurs)

1. Rebuild Release. Open the same original OPT-2 project, not the composited QSV.mp4 as a source.
2. Pause at about 15 s, seek 0 -> 8 -> 15 -> 0 s. At each destination do NOT press Play: wait a few seconds and check the correct scene appears automatically while still paused.
3. Press Play after a seek and verify normal playback. Test a fast repeated scrub, a same-position click, and return to Source Preview.
4. Export once with the previously successful QSV settings only if the seek check passes; Cancel may also be smoke-tested without modifying the original file.

Report build success; automatic paused seek result; any Loading/Seeking timeout; Play/Pause behavior; QSV/Cancel result. If stalled, copy the status-bar timeout / Qt console last-frame-PTS diagnostic. If Windows integration regresses, revert these four modified files to ee0d223 and remove this document; OPT-1 transport is unchanged.
