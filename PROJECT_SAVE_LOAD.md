# Project Save/Load (Timeline + Media, schema v1)

Based on confirmed Clip Properties commit `63e686ef7aef0688bc681e82ea6c5b4e6635c07b`.

## User workflow

- File > Save Project / toolbar Save Project / Ctrl+S writes `.wfsproject`.
- File > Save Project As / Ctrl+Shift+S writes another project file.
- File > Open Project / Ctrl+O restores a saved project without merging it into the current Timeline.
- New Project / Ctrl+N and normal window close offer Save / Discard / Cancel for applied Media/Timeline changes.
- Apply Clip Properties drafts before saving. Pending text is not a committed edit.

The JSON file stores the Media list, source references (also for clips removed from
Media), track names/colors/order, lock/visibility/audio-enabled states, clip IDs,
Start/Duration/Source In/source duration, selection, zoom, Playhead, scroll and the
current single-source Preview reference/position. Open restores that Preview
paused, when the file and seek are available. It does not auto-import the source
again. Undo/Redo starts with one baseline after Open/New; history is not serialized.
Undo to the last saved content clears the modified marker. Navigation alone does
not mark content dirty, but its latest state is captured on explicit Save.

## Scope

This is a **Timeline + Media project**, not yet a complete scene preset.
Effect/Spectrum settings remain session-only and are neither saved nor reset by
Open. Their controls, renderer and Export implementation are unchanged. The File
save dialog and unsaved-change prompt identify this scope.

No media bytes are embedded/copied/deleted. Relative paths are resolved beside the
project first, then the original absolute path if it still exists. Missing sources
can be relinked while opening a project (see below). Unresolved references may be
kept offline. This does not implement multi-clip playback, audio mixing,
Timeline Export, or persistence of the pending Clip Properties text/Undo history.

## Media Relink (on Open Project)

When a source is offline, choose Locate to select the original file at its new
location, Skip this source to continue with other missing sources, Open remaining
offline to retain all remaining unresolved references, or Cancel to abort Open.
Cancelling the file picker returns to the same missing-source prompt. The last
chosen directory is reused for subsequent searches during this Open.

Relink updates every exact matching source reference in Media, Timeline (including
clips removed from Media and locked tracks), and Preview. It does not add clips,
change names, IDs, positions, source in-points, durations, track states, or copy
or delete any files. It rejects nonexistent/unreadable files, project files, and
targets already referenced as another source (including canonical-path aliases).
Select the same original media: the file content and actual duration are not
verified. It is not a replace-media or automatic folder-search function.

All relinks are staged in the candidate document; Cancel leaves the active
project unchanged (apart from any Save explicitly chosen before opening).
After a successful Open with relinks, the project is marked modified, even for a
Preview-only relink. Save Project persists the new paths. The on-disk project is
never rewritten automatically. Undo history starts at the opened state as before.
Schema v1 is unchanged; no relink command for an already open project is added.

Added Qt tests for relinking all references, round-trip, unchanged clip timing,
locked tracks, rejected targets, clip-only and Preview-only references. These
tests require the Qt SDK and are not claimed as executed in the development
environment. Windows acceptance: save a project with repeated instances of one
video, move the original outside the project folder, reopen and Locate it. Verify
all instances and Preview use the new source, then Save and reopen without a
missing-source prompt. Repeat with Skip and Cancel.

## Integration and safeguards

`main.cpp` constructs the ProjectController after MainWindow. `mainwindow.h` only
adds its friend declaration; **mainwindow.cpp is byte-for-byte unchanged**. The
adapter replaces the Save placeholder and visible New action, reuses the existing
New action for Preview/analyzer cleanup, and wraps only durationChanged handling
to separate normal Import Video from restoring project metadata. No renderer file
or existing Timeline interaction implementation is replaced.

Projects have an explicit format, scope and version. Decode validates the whole
candidate before changing any document. Bounds include 16 MiB, 256 tracks, 10000
clips/media, valid IDs/colors/timing, source limits, no same-track overlaps, and the
existing 12-hour Timeline bound. Unknown versions, fractional/invalid times,
duplicate clip IDs and malformed fields are rejected. A failed read leaves the
current project intact. A failed save leaves the dirty state/path unchanged.

QSaveFile uses temporary-file commit with direct-write fallback disabled. Saving
over a referenced media file is refused, including canonical-path aliases. New/Open
also clear pending automatic imports and old Undo state. Export must finish or be
cancelled before replacing/closing a project. Playback metadata restoration is
source-guarded, cancels on a new source, and has a finite seek timeout.

## Validation performed for this change

- Native C++17 project rules: **931 checks passed** with GCC, strict warnings,
  AddressSanitizer and UndefinedBehaviorSanitizer.
- Standalone CMake/CTest project-rules target: **1/1 passed**.
- Existing Clip Properties validation/timecode suite: **2083 checks passed**.
- Four edited integration files were reconstructed and checked against their exact
  base Git blob IDs before patching; mainwindow.cpp and rendering sources are not edited.
- Qt JSON/filesystem/Timeline round-trip tests are included, **not executed locally**:
  this environment has no Qt SDK. A Windows/Visual Studio application build and GUI
  acceptance are not claimed by these local checks.

```sh
cmake -S tests/project -B build-project-rules -DBUILD_QT_PROJECT_TESTS=OFF
cmake --build build-project-rules
ctest --test-dir build-project-rules --output-on-failure
```

With Qt >= 6.5 including Core, Widgets and Test:

```sh
cmake -S tests/project -B build-project-qt -DCMAKE_PREFIX_PATH="<Qt prefix>"
cmake --build build-project-qt --config Debug
ctest --test-dir build-project-qt -C Debug --output-on-failure
```

Qt cases cover round-trip data and selection, Source In, locks, undo baseline,
malformed schema/types/IDs, failed write preservation, media overwrite protection,
relative relocation/fallback, retained missing files and navigation-only changes.

## Windows acceptance

Import two videos; move/trim a clip, change a track lock/visibility and zoom. Save,
New, then Open: verify all saved Media/Timeline data and Source In, no duplicate
clips, paused Preview, and an empty old Undo stack. Edit and close: test Cancel,
Save and Discard (including cancelled Save As). Try an invalid JSON/unsupported
version: the current project must remain. Temporarily move a source: test Cancel,
then Open with references retained. Save As into another directory and reopen it.
Finally verify Preview, Glow, Waveform and Export still follow the existing path.
