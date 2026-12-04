# OPT-4.3b.1 — Effect Controls / Keyframe Panel Refresh

User approved this scoped UI change before the remaining P6 many-clip and
keyframe validation. P1–P5 at 63368b6 were reported working; P4 confirmed
clip candidate culling (876 paints, 16644 universe, 2070 candidates,
3.021 ms mean, 18.9982 ms max) on 19 clips with zero keyframes.
Accepted rollback remains 10b0b63; 63368b6 is the partially validated
paint checkpoint. e700584 is its docs-only successor.

## Workflow
Use the existing context menu Video Transform / Transition / Keyframes
or Effect Keyframes. A modeless, clip-bound Effect Controls window opens:
left property rows and aligned right clip-local time lanes, Motion,
Opacity and Transition groups, visible diamonds, previous/next, add/delete,
reset, numeric values and existing Linear/Smooth/Hold interpolation.
Click or drag the ruler, click keys, or enter exact 0.01% clip position.
Only user navigation sends existing seek/scrub signals. End key 100%
seeks to last playable millisecond and retains its normalized position.
Each explicit edit commits via existing setClipAnimation validation/history.
Changes apply immediately; Close is not Cancel. Undo/Redo remains the
existing Timeline history. Playback updates are throttled to 80 ms;
editing disabled while playing, during a Timeline gesture, or outside the
clip. Click Start/ruler/key to seek into the clip and edit.
Close panel on another selection, locked track, hide or project replacement;
one window per selected clip, no stale reference to old project.
No new schema, rendering, interpolation, decoder or export changes.

Supported Video: existing X/Y percent offsets, scale, rotation, opacity;
fade/wipe through black and in/out duration (ms). Effect rows use only
existing animatable integer specs. One key is constant; a second key
animates the value. Numeric edit at a non-key position adds a key; K or
Reset removes all property keys and restores base/default (Undo available).
No Anchor Point, Blend Mode, time remapping, advanced curve editor or
drag-retiming. Full-clip lane plus precise position and navigation.

## Runtime acceptance
K1 Open Video and Effect panels from context menus; verify supported rows,
resize/scroll, close/reopen and unchanged value ranges.
K2 Add two keys, edit value and interpolation, previous/next, exact %,
diamond navigation/delete, reset and 100% end key. Verify transition type
and durations; set wipe then a nonzero duration.
K3 Playback/paused Seek/Scrub in both windows, Preview updates on committed
edits, no feedback seeks, no edits during playback.
K4 Undo/Redo, Save/Open, clip selection, track lock, New/Open project
including reused clip ID; panel must not target a stale clip.
K5 Existing Follow, Zoom, Fit, linked editing, transitions, short QSV
export and Preview/Export animation parity.
After K1–K5, P6/OPT-4.3b.2 many clips and dense keyframes must be validated
before OPT-4.4 begins. Tests and docs are repository-only; delivery ZIP
contains changed/new application source/build files only.

Standalone key policy and Qt integration tests added. Qt/Windows GUI
build and execution remain pending.

## Candidate delivery and verification
Runtime: `5fafedd62845fbc22d417572804be5f7776d9a96`. Overlay: https://github.com/Huytrhg/WaveformStudio/archive/8035d4b3232d661b8de28c0bce404002ddf9840c.zip
Six application files over 63368b6: CMakeLists.txt, animationeditor.h,
animationeditorpolicy.h, timelineproject.cpp, timelinewidget.cpp,
timelinewidget.h. Blob identities verified against runtime. GitHub archive
tree verified; archive binary not independently downloaded. Do not merge.
Exact policy, timelineanimation dependency and test Git blobs matched
local sources; 200267 standalone C++ checks PASS in optimized and
ASan/UBSan builds. Qt integration fixture added but not executed here;
no Qt/Windows build, visual inspection or playback/export measurements.

## OPT-4.3b.1 functional acceptance and OPT-4.3b.2 validation — 2026-12-04

User report for runtime 5fafedd62845fbc22d417572804be5f7776d9a96:
- Build: not confirmed (preserve the report as given).
- K1 Panel & Layout: PASS.
- K2 Keyframe Editing: PASS.
- K3 Timeline & Preview Synchronization: PASS.
- K4 Undo/Redo & Save/Open: PASS.
- K5 Regression & Export: PASS.
- Note: all checks passed; no additional issue reported.

Functional acceptance of OPT-4.3b.1 only. Use 5fafedd for remaining P6 / OPT-4.3b.2, with 10b0b63 retained as the earlier fully accepted rollback. No new application changes, build package or independent Qt test execution. Full OPT-4.3b remains open.

P6 suggested workload: work on a Save As copy, aim for roughly 50–100 total clips and 100–300 keys (not strict acceptance thresholds). Create a short animated Video clip with two or three keys per property, duplicate with Ctrl+D (existing duplicate copies clip animation), and verify a duplicate retains keys. Include an animated effect clip if practical. Enable Help > Long Project Profiling (5 s). Exercise 30–60 seconds of detail-zoom playback, 30–60 seconds of Fit/zoom/scroll/seek and editing with Effect Controls, then pause and stop profiling. Verify Undo/Redo, Save/Open and a short export including animated clips. Send WFS-OPT4.1 start/sample/stop lines, actual counts and observed responsiveness/errors; no need to compute metrics. Assess candidate ratio, mean/max paint, stable-playback index rebuild deltas, memory and keyframe behavior. No numeric FPS gain or leak-free claim without comparative evidence. Advance to OPT-4.4 only after P6 acceptance; record Build confirmation separately if available.
