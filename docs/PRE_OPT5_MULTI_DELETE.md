# Pre-OPT5b — Multi-clip Delete & Ripple Delete

Accepted baseline 5c37be032a95565ad923659125017f513a6469de: user confirmed Release U1–U5 PASS, Undo/Redo, linked A/V, track lock, Save/Open, Playback/A/V and Export PASS. User requests multiple selected clips delete and ripple delete before OPT-5.1.
- Delete/Backspace deletes all selected logical clips and reciprocal linked partners, without changing surviving positions.
- Shift+Delete invokes multi-ripple when a group is selected; existing single clip/pair and bounded gap ripple remain unchanged. Right-click within group preserves selection and offers Delete Selected Clips / Ripple Delete Selected Clips. Right-click elsewhere retains old single context.
- Multi-ripple removes selected intervals per track, shifts surviving unlinked clips by the total earlier removed duration on their own track. For surviving linked pairs use union of removed intervals on the two tracks (overlaps count once), preserving exact A/V sync. Unaffected tracks do not ripple except affected linked partners. Existing gaps are not globally collapsed. Some complex arrangements cannot satisfy this policy without overlap or changing clip order; reject entire edit rather than displacing unrelated clips.
- Planner validates IDs, reciprocal links and initial/final non-overlap, checks all removals and shifted survivors against locked tracks, deduplicates selection and uses cached prefix interval sums. Both commands stage model once and commit one history entry. No partial edits. Undo/Redo restore model; selection remains transient, previous primary ID only (unchanged schema). No new behavior for group Copy, Trim or Duplicate.
- Added pure C++ deterministic/random planner checks and Qt widget tests; Windows build and GUI testing pending. No modifications to audio, playback, proxy, export or project serialization.
## Validation
M1 Ctrl/Marquee select several nonadjacent clips (including linked pairs); Delete and right-click Delete Selected Clips; verify gaps remain, one Undo/Redo.
M2 Select adjacent/nonadjacent clips on same and multiple tracks; Shift+Delete and group context menu; verify cumulative shift, no double linked duration, unaffected tracks, source in/keyframes and A/V.
M3 Lock selected track/linked track or create an overlap in linked destination; both commands reject atomically when applicable. Undo should not consume a failed operation.
M4 Single Delete/Ripple and bounded gap Ripple, group move, split/trim, save/open, playback/short export smoke. Release rebuild. Rollback 5c37be0; OPT-5.1 not started.
