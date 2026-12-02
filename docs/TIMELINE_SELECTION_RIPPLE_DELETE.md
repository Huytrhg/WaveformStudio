# Timeline Selection & Ripple Delete

Date: 2026-12-02 (Asia/Ho_Chi_Minh)
Accepted workspace baseline: 85ef2c5ab48565e03b54e99e765daa3fe5f0609f
Candidate runtime: 21fdc737949b5858b50c8af249cdece405c18217
Delivery-only commit: a6772a6583adca8c38d6dd20c4a5098e96f2c4bc
Status: ACCEPTED by user, T1-T4 PASS on 2026-12-02. Latest accepted runtime: 21fdc73.

## User acceptance and additional requests

User reports U1-U5 PASS on 85ef2c5 (Lines color swatches, trim cursor,
pointer-cut mode and Undo/Redo, Audio waveform, mixed multi-media Import).
Accept that workspace checkpoint for its tested scope. User requests
two additional refinements: matching thin white selection outlines for
Video and Audio, and working Premiere-like Ripple Delete of the gap
between clips. These are separate follow-up edits; OPT-2 remains accepted
at d43190b, OPT-3 is still not started.

## Implementation

- Audio selected outline uses four exterior one-logical-pixel filled
  strips, drawn after neighboring clips and drag ghosts, before the
  Playhead and guides. No inward stroke, no waveform inset, no lighter
  selection fill. Video/effect outlines and linked selection detection
  unchanged. Unselected Audio remains borderless. At touching clips
  the exterior side may cover a single boundary pixel of the neighbor;
  this is a visual divider, not a reduction in the selected waveform
  rectangle. Invalid drag ghost keeps the error tint/outline.
- Previous Ripple Delete refused affected linked clips and only operated
  on selected clips. Gap context menu now offers Ripple Delete for a
  bounded actual empty interval between two clips on the clicked track.
  Click a gap to highlight/select it, then Shift+Delete; right-click is
  also supported. Existing ruler/Playhead scrub precedence and cut-mode
  left click remain unchanged. Gap selection is transient and clears
  on ordinary selection, model history recording or history/project
  restore. No leading/trailing/empty-track infinite-gap removal.
- New pure C++ timelineripple.h computes the whole edit before applying
  it. Gap removal shifts all clips starting at/after gap end on the
  selected track by the exact gap length. Selected-clip Ripple Delete
  removes that clip and shifts its same-track suffix by its duration.
  Include exactly the reciprocal linked partners of affected clips in
  the same removal/shift. Clip IDs, durations, source offsets, fades,
  animation data and links of surviving clips preserved. No automatic
  deletion/shift of unrelated clips on other tracks, including unrelated
  effects/music. Other gaps on the same track retain their length.
  This is track-scoped ripple plus linked partners, not all-sequence
  Premiere sync-lock ripple. Project canvas and Playhead unchanged by
  the edit; existing playback plan refresh can clamp when plan end
  changes. Preserve existing timeline time conversion.
- Reject invalid/overlapping model ranges, duplicate IDs, invalid
  reciprocal timing, locked target or affected linked track, or
  destination overlap on any track. Validate final intervals sorted
  by start, not assuming vector ordering. Failure returns no changes;
  stage complete replacement and swap only after success. One history
  commit, existing Undo/Redo and playback/audio/effect plan refresh.
  No new project schema or media file changes.

## Verification

Standalone optimized C++17 (-O2 -Wall -Wextra -Werror -pedantic) and
ASan/UBSan (-O1 -g -Wall -Wextra -Werror -pedantic -fno-omit-frame-pointer
-no-pie): 35026 checks PASS each, including bounded/unsorted gaps,
linked/unlinked selected clip ripple, precise suffix shifts, 5000 random
linked-pair layouts, locked tracks, unrelated tracks, duplicate/missing
links, initial overlap and blocked destination. Exact tested blob hashes:
timelineripple.h 84e37963cb99156db25020af26397b704e5340a7
tests/project/test_timeline_ripple.cpp 916d4a4e4df61c057a4d7615da8a1b6ee5d8580c
Qt regression tests added for actual mouse/Shift+Delete, linked ripple
from either track, source offsets, Undo/Redo, locked/collision atomicity,
and exterior Audio selection pixels vs unchanged waveform pixels.
No Qt SDK available in assistant environment; Qt tests not executed,
native menu/outline appearance and Windows playback after edit not
independently verified. No claim of universal Premiere parity.

Only four runtime/build files and three developer test files differ
from 85ef2c5. No renderer, audio, encoder, proxy, import, cut-policy
or persistence schema edits. Verified four-file delivery tree/blobs
match runtime; ZIP binary not independently downloaded.

## Delivery

https://github.com/Huytrhg/WaveformStudio/archive/a6772a6583adca8c38d6dd20c4a5098e96f2c4bc.zip
Delivery-only branch delivery/timeline-ripple-21fdc73: download only,
never merge. Four files CMakeLists.txt, timelineripple.h (new),
timelinewidget.cpp, timelinewidget.h. Overlay on 85ef2c5, Run CMake,
Clean Project, Rebuild Project (Release). Keep valid proxy caches.

## Targeted Windows checks

T1: Select Video, Audio, linked pair, deselect; thin white outlines,
no inward Audio waveform border. Adjacent clips show narrow divider.
T2: Right-click gap and choose Ripple Delete; also click gap then
Shift+Delete away from Playhead hit zone. Verify gap closes exactly,
all subsequent clips on target track shift equally; linked partners
move with them, unrelated tracks do not move.
T3: Selected-clip Ripple Delete, linked/unlinked cases, Undo/Redo,
locked partner and collision rejection. No edits on failure.
T4: Save/reopen edited project, play through newly adjacent cut,
verify source content and A/V alignment. No need to rerun all OPT-2
unless a regression is observed.

Targeted follow-up is now accepted. Proceed with planned OPT-3 when requested; use 21fdc73 as the accepted starting baseline.

## Timeline Selection & Ripple Delete acceptance (2026-12-02)

User confirms T1-T4 PASS on 21fdc737949b5858b50c8af249cdece405c18217, with no additional issue in the report: synchronized Video/Audio selection outline without shrinking the waveform, gap Ripple Delete via context menu and Shift+Delete, linked clip Ripple Delete/Undo/Redo/locked-track protection, and Save/Open plus playback through the edited cut without observed A/V mismatch. Accept this runtime as the latest rollback and starting baseline for the next phase. Workspace U1-U5 remain accepted at 85ef2c5; OPT-2 remains accepted at d43190b. The scope remains same-track ripple plus linked partners, not all-sequence sync-lock ripple. This is user-reported Windows validation, not independent Qt execution, pixel measurement or a new export performance benchmark. No runtime changes or new build package for this acceptance. OPT-3 GPU Export Acceleration is the next planned phase, ready to begin when requested; implementation has not started.
