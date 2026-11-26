# Timeline Clip Properties

Based on the confirmed Media Management commit `10859c1d1c792588c9193ac10ccadc9c59d86259`.

## Usage

Select a Timeline clip. The inspector appears alongside the Timeline, separate from
Effects Properties. Start and Duration accept `HH:MM:SS.mmm`; End is read-only and
computed as Start + Duration. Apply (or Enter) commits both fields as one Undo step.
Revert discards the pending text. Clip and Track are read-only; hover Clip for its
source path. Drag, trim, selection and Undo/Redo refresh the inspector.

Start moves the project position without changing Source In. Duration trims or
restores the right edge, limited by the remaining source length when known.
Left-trimming also updates Source In. Adjacent clip edges may touch; overlaps on
the same track are rejected. Locked tracks reject timing edits, moves, trims,
deletions and insertion. Invalid drops are cancelled. Escape cancels a drag.

The minimum clip duration is 1 ms and the fixed-width Timeline ends at 12 hours.
The old Add Clip API lacks source metadata: such clips show an unknown-source
warning rather than an invented source bound. Auto Import remains deduplicated;
manual Add to Timeline still supports multiple instances of a Media item.

## Integration and scope

Unlike the offline ZIP, this branch installs the inspector from the Timeline
module after its existing scroll-area host has been laid out. The hook only wraps
a directly contained scroll area in a vertical host layout. It is idempotent and
skips hosts which already contain `clipPropertiesPanel` (including the ZIP's
explicit MainWindow integration). Unrelated or standalone widgets are left alone.

`mainwindow.cpp`, `mainwindow.h`, the GPU renderer, effect implementations and
Export code are unchanged. CMake only lists the two new headers. The Timeline
sources retain their existing public insertion, playhead and history APIs.
No Python installer is required for a checkout of this commit.

This is a Timeline data/UI feature, not sequenced multi-clip playback, audio mixing,
project persistence or Timeline-based Export. Source In is stored for future
playback/export integration; it does not imply those integrations exist now.

## Tests

Standalone shared C++ rules suite: 2,083 checks passed locally with GCC C++17,
`-Wall -Wextra -Werror -pedantic` and Address/UndefinedBehavior sanitizers.
Standalone CMake/CTest suite also passes. The offline installer has 12 passing
tests, but is not used for this GitHub deployment.

```sh
cmake -S tests/clipproperties -B build-clip-rules -DBUILD_QT_CLIP_TESTS=OFF
cmake --build build-clip-rules
ctest --test-dir build-clip-rules --output-on-failure
```

The Qt widget suite is included but was not run locally: this environment has no
Qt SDK. It additionally covers automatic host integration, duplicate prevention,
source bounds, both trim directions, cross-track editing, locks, Undo/Redo,
selection synchronization and cancelled/invalid edits. With Qt >= 6.5 and Test:

```sh
cmake -S tests/clipproperties -B build-clip-qt -DCMAKE_PREFIX_PATH="<Qt prefix>"
cmake --build build-clip-qt --config Debug
ctest --test-dir build-clip-qt -C Debug --output-on-failure
```

Windows acceptance: import a 30-second video, set Start 5s and Duration 20s, check
End 25s, then Undo/Redo. Trim the first 5s and verify Duration cannot exceed 25s.
Check that locked tracks and overlapping numeric edits are rejected. Verify
Playhead click/drag, Media insertion/removal, Track Controls, Preview and Effects.
A local Windows/Qt GUI or Visual Studio build is not claimed by this document.
