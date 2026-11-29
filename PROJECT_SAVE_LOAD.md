# Project Save/Load (Timeline + Media + Effects + Audio + Animation, schema v7)

Based on confirmed Clip Properties commit `63e686ef7aef0688bc681e82ea6c5b4e6635c07b`.

## User workflow

- File > Save Project / toolbar Save Project / Ctrl+S writes `.wfsproject`.
- File > Save Project As / Ctrl+Shift+S writes another project file.
- File > Open Project / Ctrl+O restores a saved project without merging it into the current Timeline.
- New Project / Ctrl+N and normal window close offer Save / Discard / Cancel for applied Media/Timeline/Effect changes.
- Timing is edited by drag/trim/split; the fixed Clip Properties inspector is no longer present.

The JSON file stores the Media list, source references (also for clips removed from
Media), track names/colors/order, lock/visibility/audio-enabled states, clip IDs,
Start/Duration/Source In/source duration, selection, zoom, Playhead, scroll and the
current single-source Preview reference/position. Open restores that Preview
paused, when the file and seek are available. It does not auto-import the source
again. Undo/Redo starts with one baseline after Open/New; history is not serialized.
Undo to the last saved content clears the modified marker. Navigation alone does
not mark content dirty, but its latest state is captured on explicit Save.

## Scope

Schema v2 saves project-wide Effect Properties for Spectrum (all five modes,
position, size, opacity, bar/particle geometry, glow, peak hold, gradient speed,
curve controls, color mode, solid color, interpolation and gradient stops),
Bokeh, Audio Zoom, Audio Shake, Exposure Pulse, Glow Overlay, Rain Glass and
Particles. All effect enable switches and the existing sliders/combos are
included. Bokeh colors and both editable gradients are saved as ARGB colors
(8 bits per channel) with their actual stop positions, not local preset names.

Open restores both the controls and existing effect setters. New Project and
opening legacy schema v1 reset effects to startup defaults. Old files remain
readable; saving in the updated app writes schema v3 with explicit track types, v4 with
nondefault audio settings, or v5 with typed Effect Clips. Older app versions may not open these. Changes to Effect Properties count as unsaved edits. Timeline
Undo/Redo still covers Timeline edits only, not Effect Properties changes.

Renderer selection (CPU/GPU), transient audio/animation phases, user preset
library, selected Effects page and export settings are not project properties.
The project-wide settings above remain separate from the scheduled Effect Clips introduced in Package 4.

No media bytes are embedded/copied/deleted. Relative paths are resolved beside the
project first, then the original absolute path if it still exists. Missing sources
can be relinked while opening a project (see below). Unresolved references may be
kept offline. This does not implement multi-clip playback, audio mixing,
Timeline Export, or persistence of the pending Clip Properties text/Undo history.

## Track and Clip Editing (Package 1)

- Add Track opens a typed Video / Audio / Spectrum / Overlay menu. Right-click
  a track label or empty area for Rename, Delete, Move Up/Down and track controls.
- Track type is independent of its name. v3 stores it explicitly; v1/v2 infer
  Audio/Spectrum/Overlay from their name prefixes and otherwise use Video.
  Track order, names, lock state and clip data round-trip through Save/Open.
- Select a clip and set the Playhead inside it: S splits; Ctrl+D duplicates in
  the first free interval at or after the original end. Ctrl+C/X/V copy/cut/paste
  within the Timeline; paste uses the selected track and exact Playhead and
  rejects overlap. Shift+Delete ripple-deletes on that track only, shifting
  subsequent clips left by the removed duration while retaining existing gaps.
  Other tracks, canvas length and Playhead are unchanged.
- Snap is opt-in on the Timeline toolbar, with an 8-pixel tolerance to the
  Playhead, zero and destination-track clip edges. Shift bypasses it. Numeric
  properties, split and paste remain exact. The toggle is session-only.
- Mutations are one Undo/Redo step each. Locked tracks reject mutations; reordering
  cannot displace a locked track. Copy from a locked track is read-only. Delete
  Track requires confirmation in the UI and keeps at least one track.
- Clip source metadata is preserved; split advances Source In for known media.
  Legacy placeholders with no known source keep Source In zero. Clipboard is
  internal, cleared on Open/New, and not saved. Undo history is not serialized.
- Existing cross-track drag and paste are allowed for all track types at this
  editing stage. Type-specific media compatibility and actual multi-track
  playback/compositing, effect clips and Timeline Export were outside Package 1. The legacy Add Clip placeholder is unchanged.

Tests are added for typed track management, split, duplicate, clipboard, ripple,
locks, snapping and v3 round-trip/legacy migration. Run the existing
tests/clipproperties and tests/project CMake targets with Qt for widget tests.

## Video Track Playback (Package 2)

- Import Video retains the original source-preview behavior. Click Timeline
  Preview or click/scrub the ruler to enter Timeline mode. The existing Play,
  Pause, start, previous/next and position slider then use project time.
- The transport uses one QMediaPlayer and a precomputed half-open interval
  schedule. Visible/enabled Video tracks are opaque layers, top row first.
  Source time = Source In + (project time - clip Start). The scheduler switches
  at each winning-layer boundary and pauses project time during media loading.
- Gaps, source-less legacy clips and unavailable/short sources show black and
  advance for the remaining interval while playing. Missing foreground sources
  do not reveal lower layers. Playback stops at the last Video clip end,
  including hidden Video clips. Package 3 extends playback through Audio clips;
  Package 4 also extends playback through typed Spectrum and Overlay clips; unused canvas and legacy effect placeholders do not extend it. Lock is editing-only.
- Scrubbing pauses and coalesces source seeks. Track edits/Undo/Redo rebuild
  the schedule. No project schema change. Save retains the project Playhead;
  Open restores the original paused Source Preview, and Timeline mode can
  then resume from the saved Playhead.
- Turn Timeline Preview off to return to single-source controls for the current
  loaded file. Import Video also leaves Timeline mode. Source Export is
  explicitly disabled in Timeline mode to avoid exporting the wrong timeline.
- Package 3 replaces Timeline audio with the mixed PCM path described below. Source switches may incur
  decoder/seek/analysis latency. This is not frame-accurate or gapless editing,
  simultaneous multi-video alpha compositing, transitions, or Timeline Export.
  The old Add Clip command creates source-less placeholders; use Import Video
  or Project Media Add to Timeline for actual playable video clips.

Tests: tests/project/test_video_plan.cpp exercises scheduling, boundaries,
source offsets, gaps, overlap priority, visibility, reorder and non-Video
tracks without Qt. Windows acceptance: Import two distinct videos; trim the
second, insert a gap, enable Timeline Preview and play across boundaries.
Seek into each clip/gap; overlap a foreground clip in a higher Video track and
toggle visibility/reorder. Verify the lower clip resumes at its mapped source
offset, the gap is black (including native GPU preview), and Save/Open keeps
the Timeline Playhead. Verify Source Preview and single-source Export separately.

## Audio Track (Package 3)

Import Audio decodes the first audio stream using the existing FFmpeg executable.
The real decoded duration is added to Project Media and an Audio track; repeated
imports select the existing Media entry. The Media Add to Timeline action routes
Audio and Video by type. Source files are never modified. Click Import Audio again
to cancel a pending import (the cache decode may finish in the background).

Right-click an Audio track for Volume (0-200%), Mute/Unmute and Solo. Audio
visibility is a visual row control; mute is the audio switch. Solo suppresses
non-solo tracks and embedded video audio. Right-click an Audio clip for fades
in milliseconds; fades multiply when they overlap. Right-click a Video clip for
Detach Audio, which inserts a same-time source reference on an available Audio
track and suppresses its embedded audio, without writing an extracted audio file.
Detached clips are independent; restoring embedded audio may duplicate it unless
the detached clip is removed/muted. Volume/fades/solo/detach are undoable.

Timeline Preview mixes the winning Video source audio (unless detached) and
all eligible Audio tracks into 48 kHz stereo signed 16-bit PCM, with linear
gain/fades and saturation, using QAudioSink. Audio clips extend playback beyond
video, including audio-only projects. Gaps use a black background with Spectrum
from the mix. Source Preview/Export still use the original player/analyzer.

FFmpeg decodes asynchronously into temporary disk cache (512 MiB per source,
2 GiB total, 10-minute decode timeout), not embedded in project files. The
cache is discarded on New/Open/close; waveform uses real 100-ms peak bins.
Missing, silent or failed sources contribute silence. Cache preparation can
lag playback, with silence until decoded. The output device must support
48 kHz stereo Int16. Video/gap clock drives the audio queue with bounded
drift resynchronization; frame/sample-accurate synchronization and export
are not promised. Timeline FFT uses the mixed signal with basic log bands,
not all the source analyzer's visual enhancement stages.

Schema v4 is written when nondefault mixer/fade/detach data exists; legacy
v1-v3 read with defaults. The fixed Clip Properties panel is removed; timing,
trim, split and their validation remain internally. No permanent replacement
panel is added.

## Spectrum and Overlay Tracks (Package 4)

Choose an effect in Effect Library and drag it to a compatible unlocked Track.
New effect clips default to 10 seconds or the remaining project time limit.
Trim, split, copy, duplicate and move as before. Source-less legacy placeholders
are not automatically converted.

Spectrum clips support Bars, Lines, Circular, Filled and Dancing Particles.
Overlay clips support Bokeh, Rain Glass, Glow, Audio Zoom, Audio Shake,
Exposure Pulse and Particles. Select an effect clip to edit its own validated
values, including colors/gradient stops, in the existing Properties panel.
No extra Clip Properties inspector is reintroduced. Changes are undoable.

Timeline Preview uses half-open clip ranges [Start, End) and respects track
visibility and enabled state (lock affects editing only). The Timeline effect
schedule is always authoritative: effects are off outside their scheduled
ranges, including projects with no typed effect clips. Source Preview hides
Spectrum; the legacy Source Export retains its separate global configuration.

Multiple overlapping Spectrum clips are composited bottom-to-top with the
existing CPU SpectrumRenderer. A single Spectrum retains the existing GPU
path when its mode supports it. Different Overlay types can run together
in the existing renderer's fixed order; if the same Overlay type overlaps,
the uppermost visible Track wins. The renderer does not yet support multiple
independent instances of the same Overlay type. Audio-reactive envelopes and
peak history are shared; multi-Spectrum phases use clip-local project time.
Effect-only clips extend Timeline playback; Bokeh/Rain/Particles/Glow may
render on black gaps, while Zoom/Shake/Exposure require a video image.
Package 5 adds keyframes and Package 6 adds Timeline Export.

Schema v5 stores typed clips and their full independent validated snapshots
(including v4 Audio fields); older v1-v4 files still read. Legacy apps do not
read v5. The Source configuration is saved separately and never overwritten
by schedule changes. Tests cover timing, visibility, overlap priority, effect
clip data validation, Undo/Redo and JSON round-trip.

## Advanced Editing (Package 5)

Right-click a sourced Video Clip and select Video Transform / Transition /
Keyframes. Right-click an Effect Clip and select Effect Keyframes. The modal
editor has a property selector, relative clip position (0–100%, 0.01% steps),
value, outgoing interpolation (Linear, Smooth ease-in/out, Hold), Add/Update,
Remove, Clear property and At Playhead. One key holds a constant value;
before the first and after the last key the nearest endpoint is held.
Press OK to commit the draft as one Undo step. Diamonds on the clip indicate
key positions; dark triangles indicate transition ranges.

Video parameters: X/Y offset in percent of canvas (-100 to 100), scale
(10–300%), rotation (-180 to 180 degrees), opacity (0–100%). These transform
the winning video image before existing overlays and Spectrum; opacity reveals
black, not a lower Video Track. Existing source fit, Audio Zoom and Shake
continue to compose with the transform. Source Preview is reset to identity.

Effect animation supports the continuous integer slider properties in the
clip's own effect group, including position/size/opacity, glow and reactive
strength/speed parameters. Switches, style/shape choices, colors and gradients
remain static clip properties. Values are evaluated at project time and rounded
to the existing integer setter ranges. Animated speed parameters change the
existing phase/envelope behavior; they are not a fully deterministic phase
integration. No renderer shader changes.

Transition options: Fade through black and horizontal Wipe through black,
each with independent in/out duration in milliseconds. Set Fade Out on the
outgoing clip and Fade In on the next clip to make a dip to black at the cut.
These affect video only; independent Audio fades are unchanged. The existing
single-player architecture does not implement overlapping two-source cross
dissolve or reveal lower tracks. Source switching latency remains.

Animation curves are relative to clip length: move/copy/duplicate retain
the normalized pattern, trim retimes it, and split copies the pattern to
both resulting clips (retimed independently); the incoming transition is
retained only on the first half and outgoing only on the second. Transition
durations are limited to each current clip length during evaluation.

Schema v6 stores nondefault animation/transition data; v1-v5 remain readable.
Timeline Export is implemented in Package 6. The existing GPU compositing path can still consume
the transformed CPU background; animated transforms force background refresh
and may increase Preview cost. Tests cover interpolation, limits, transition
envelopes, Undo/Redo and v6 round-trip.

## Timeline-only effects and Properties (before Package 6)

Preview no longer renders a default Spectrum. Timeline effects are opt-in:
only visible/enabled typed clips active at the Playhead render. Drag effects
from the library to the matching track; the Add Effect Layer button is removed.
Select a clip to use the existing right-hand Properties panel. No effect
selection shows a neutral instruction; locked tracks are read-only. The
editor holds independent values/gradient colors rather than changing the
active renderer directly. Slider changes commit on release; other controls
commit their edits immediately. Keyframed values are evaluated separately
and the panel edits the base snapshot, not the animated value. Undo/Redo and
Save/Load continue to use the existing Effect Clip data. The Unlink toolbar
button is removed; right-click either Video or Audio clip for Unlink.

Legacy project-wide effect defaults are retained for new clips and the
old Source Export configuration, but are not used as a fallback in Timeline
Preview. Source Preview never displays Spectrum. Timeline Export is implemented in Package 6. No project schema change.

## Media workflow and linked A/V (before Package 6)

Import Video probes metadata using a separate silent QMediaPlayer, without
changing the current source or playback state. Import Audio prepares the
audio cache but does not place a clip. Both imports add only a Project Media
asset. Drag the asset onto a matching Timeline track at the desired time.
The old Add to Timeline button/double click and placeholder Add Clip UI
are replaced by drag-only insertion and the Import Media menu.

A Video with an audio stream creates a Video clip and an Audio clip with
identical timing/source and reciprocal IDs. The first compatible unlocked
Audio track with space is used, or a new Audio track is created. Embedded
video audio is suppressed so the mixer only hears the Audio clip. Silent
videos create no Audio clip. After drop Timeline Preview seeks to the clip
start and remains paused until Play. If a legacy Media asset lacks audio
metadata, the first drop requests inspection; drag it again once ready.

Linked clips highlight together. Move/trim either clip changes both at the
same time; vertical moves must retain media type and the partner stays on
its own track. Both tracks must be unlocked and placements valid. Split,
duplicate, copy/cut/paste and Delete operate on both clips. The Unlink
context action removes only the linkage, keeping the original audio suppressed. Undo/Redo restore both clips together. For
single-track ripple delete or track deletion, unlink affected pairs first
to prevent accidental desynchronization. Schema v7 persists reciprocal
links and inspected Media audio metadata; v1-v6 remain readable.

Audio optimization: FFmpeg writes temporary PCM directly to disk with
one decoder/filter thread, instead of pumping raw samples into GUI events.
Waveform peak scanning runs on QtConcurrent; the mixer reads ahead roughly
one second per source. The audio queue requests a 200-ms device buffer and
feeds up to roughly 160 ms without gating on stale video position callbacks.
Drift resync requires more than 350 ms error for over one second. The
playhead repaints only dirty strips and Timeline painting skips off-region
clips/ticks. These changes reduce likely CPU/IO and audio queue pressure;
actual Windows playback and hardware latency need measurement. Existing
audio-reactive effects still react to the combined signal, and PCM mixing
and FFT remain on the GUI thread. Cache limits remain 512 MiB per source,
2 GiB total. Source file content is untouched. Qt Concurrent is required.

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
Relink continues to support both schema versions; no relink command for an already open project is added.

Added Qt tests for relinking all references, round-trip, unchanged clip timing,
locked tracks, rejected targets, clip-only and Preview-only references. These
tests require the Qt SDK and are not claimed as executed in the development
environment. Windows acceptance: save a project with repeated instances of one
video, move the original outside the project folder, reopen and Locate it. Verify
all instances and Preview use the new source, then Save and reopen without a
missing-source prompt. Repeat with Skip and Cancel.

## Integration and safeguards

`main.cpp` constructs the ProjectController after MainWindow. `mainwindow.h` only
previously added its friend declaration. Effect persistence now also adds explicit
UI bindings in mainwindow.cpp and two callback members plus a change signal in
mainwindow.h. The renderer algorithms are unchanged. The adapter replaces the Save placeholder and visible New action, reuses the existing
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

## Validation performed for the original Save/Load implementation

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

## Effect persistence validation

The Qt project suite includes v2 round-trip, custom gradients, dirty fingerprint,
legacy v1 decoding, malformed types/ranges/colors/gradients and atomic save failure.
The tests are included, not executed here without the Qt SDK. Windows acceptance:
change all eight Properties pages, enable several effects, edit both gradients and
Bokeh colors, save, New, reopen and compare controls and Preview. Change only an
effect and verify Save/Discard/Cancel. Open a legacy project and verify defaults.
Confirm a short export still uses the restored settings.

## Windows acceptance

Import two videos; move/trim a clip, change a track lock/visibility and zoom. Save,
New, then Open: verify all saved Media/Timeline data and Source In, no duplicate
clips, paused Preview, and an empty old Undo stack. Edit and close: test Cancel,
Save and Discard (including cancelled Save As). Try an invalid JSON/unsupported
version: the current project must remain. Temporarily move a source: test Cancel,
then Open with references retained. Save As into another directory and reopen it.
Finally verify Preview, Glow, Waveform and Export still follow the existing path.

## Timeline Export (Package 6)

Use the main Export Timeline button or File > Export Timeline. It exports
an immutable Timeline snapshot from time zero through the last scheduled
clip (not the unused ruler). Select 720p, 1080p or 2160p; 24/25/30/50/60 fps;
quality 18/23/28; CPU libx264 or Intel QSV. Output is MP4 H.264 with stereo
48 kHz AAC. FFmpeg and FFprobe must be installed. The old single-source
export remains under File > Export Source Video (Legacy).

A QtConcurrent worker runs FFprobe, sequential FFmpeg video decoders,
audio decoding, PCM mixing, offscreen QImage composition and a streaming
FFmpeg encoder. Video priority, gaps, source trims, linked/unlinked audio,
Mute/Solo, volume and fades follow the existing Timeline plans. Mixed PCM
also drives the existing 64-band FFT algorithm. All five Spectrum styles,
multiple Spectrum layers, the seven Overlay types, existing keyframes,
video transforms, Fade/Dip/Wipe through black are rendered at output PTS.
No implicit default Spectrum. The existing GPU Preview pipeline is unchanged.
The exported CPU effects are time-driven; GPU/CPU shapes, reactive envelope
sampling, source frame rounding and letterbox color may differ from Preview.
No two-source cross-dissolve or lower-track alpha composition.

The frame count is ceil(endMs * fps / 1000); audio is padded with silence
to the same frame boundary. FFmpeg decodes only the needed audio prefix
per source, with a 16 GiB aggregate temporary PCM limit. The worker
streams raw video frames without a full raw-video cache; temporary PCM and
staged MP4 live in the output folder. Allow enough free disk space for both
the staged and final MP4. Missing sources and decoder failures abort rather
than silently producing a broken export. Silent legacy video streams are
allowed; an explicit Audio clip without an audio stream is an error.
Clean video EOF is handled separately from decoder errors: hold the last
valid frame for at most one second of unaccounted shortfall, plus any
verified audio-only tail from stream metadata. If a trim begins near the
end and CFR decoding returns no frame, retry a native frame at the seek,
then a bounded preceding window. Partial raw frames, nonzero decoder exit
and unexplained long shortages still fail. Successful export reports held
frame count; failures include source path, source/project time and frame
index. Cancel and atomic output behavior remain unchanged.

## Cross-track alignment guides

While moving or trimming a clip, exact start/end matches with any stationary
clip edge on a different track show blue vertical guides, including both
edges when both match. Linked partners and the original moving clip are
excluded. Guides appear even with Snap disabled if times match exactly.
With Snap enabled, all tracks contribute to the existing 8-pixel snap
threshold; invalid placements are still rejected and Shift temporarily
bypasses snapping. Locked/hidden clips may serve as alignment references.
Guides disappear when the drag ends or is cancelled.

Progress and Cancel are available while the worker runs. Playback pauses,
project changes/close are blocked until cleanup. The destination is never
written over source media, and existing destination replacement requires
confirmation. A staged MP4 is checked for H.264/AAC codecs, expected resolution, video
packet count, stereo 48 kHz audio and A/V duration before QSaveFile atomically
publishes it. Cancellation or
failure prior to commit leaves the previous destination unchanged. QSV
availability depends on the FFmpeg build, driver and hardware; retry CPU
if it fails. No change to project schema or Preview audio/GPU processing.

## Workspace shortcuts and menu cleanup

Removed the unused, unlayouted QVideoWidget child of MainWindow; the actual
Preview still uses SpectrumDisplay/QVideoSink. Menu items have explicit dark
background and text colors. Space toggles Play/Pause without auto-repeat or
opening the Import dialog on an empty project. Plus/equal and minus zoom the
Timeline (including keypad keys). Toolbar zoom uses the same Playhead anchor:
keep its current viewport X, or center it if outside the viewport, clamped at
the scrollbar limits. Zoom does not change project time or create an Undo
entry. Shortcuts do not intercept editable fields, combo boxes, menus, modal
dialogs or an active Timeline gesture. No renderer or export changes.

## Compact workspace and alignment reliability

File > Import (Ctrl+I) selects one audio or video file. Common audio extensions
use the existing FFmpeg import; other files use the silent metadata probe (with
an audio-only fallback when Qt recognizes an audio stream). All imports remain
in Project Media until dragged. Removed the toolbar Import Video/Audio and Save
Project, Preview Open Video, Timeline Import Media, and Project + Import Video
buttons. Save/Load initialization now depends on File menu actions, not the old
Save button; Ctrl+S and Save As remain available. Play on an empty project only
shows a hint. No change to export, playback or PCM mixing.

Alignment guides use independently rounded start/end pixels at every zoom.
Exact matches are solid blue; same-pixel (not necessarily exact time) matches
are dashed blue. Guides render above the Playhead, and are evaluated independently
for both ends. Snap retains its existing opt-in 8-pixel threshold and placement
validation. Visual coincidence alone never edits timing. Clips narrower than one
pixel remain one pixel wide, so subpixel clips are best edited zoomed in.

## Optimization pass 1: indexed schedules, shared analysis and export timing

Audio mixing and effect scheduling query an immutable half-open interval index
built when the timeline changes. Original priority and audio summation order
are preserved. Preview and Timeline Export share the same FFT (cached Hann,
bit-reversal, twiddle and band tables) and Spectrum settings mapping. Preview
skips FFT when no enabled/visible typed effects exist anywhere in the plan.
Full-size known-opaque decoder frames without effects or transforms bypass
QPainter; other frames retain the old composition path. CPU encoder speed
presets medium/fast/veryfast are optional, default medium. Faster presets may
produce larger files or different compression quality at the same CRF.
Export shows elapsed/frame count and detailed wall-clock profiling on success;
encoder pipe time includes waiting and is not a measurement of GPU utilization.
No change to QSV settings, D3D11 Preview, project schema, output verification,
Cancel or atomic saving. CPU/GPU utilization and actual application throughput
still require Windows measurements. Preview and export are not pixel-identical:
envelope update cadence, wall-clock Overlay phases and GPU/CPU rendering differ.
