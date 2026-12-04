# OPT-4.3b — Timeline Paint & Viewport Optimization

Baseline: 10b0b63 (OPT-4.3a.1 Build, F1–F4 PASS by user report).
The original adjusted roadmap, restored from the user's screenshot on
2026-12-04, names OPT-4.3b "Timeline with many clips and keyframes."
This candidate is a scoped viewport-paint optimization within that step,
not a retune of decoder, encoder, Follow, cache, waveform sampling or editing.
The user confirmed they will test this candidate. Full step acceptance
requires representative many-clip and dense-keyframe validation too.

## Changes
- Derived per-track raster interval index, reusing the existing interval
  index and exact clip rounding, minimum width and two-pixel margin.
  Query actual dirty row spans; preserve original clip order, deduplicate
  overlapping queries and keep the original exact rectangle intersection.
- Rebuild once at a changed scale or committed model state. Drop index
  storage on history restore and project replacement through existing
  history entry path. Do not index uncommitted drag ghosts.
- Dirty ruler tick intervals and audio waveform column unions avoid
  processing the intervening pixels of distant disjoint repaint strips.
  Keep the previous 100-ms waveform source mapping and visual styles.
- Read model through const references while painting to avoid implicit
  sharing detaches. Skip track controls outside their dirty region.
- Existing Help > Long Project Profiling (5 s) gains cumulative
  timeline.paint counters for one opt-in session, no per-frame logs.
  clipUniverse counts clips on intersecting rows before horizontal culling;
  clipCandidates counts indexed candidates; clipsDrawn includes ghosts.
  waveformColumns counts visited columns; rulerTicks counts unique tick
  candidates per paint. Times are GUI paint/index CPU-wall nanoseconds,
  not GPU or end-to-end frame latency.

## Verification
Standalone test_timeline_paint: 432007 checks in both optimized and
ASan/UBSan builds on Linux (exact helper/test and existing dependency
hashes to be verified before delivery). Synthetic 10000 clips / 4s each,
240 px/s, 1392-column detail query: two candidates. Two separated
19-column strips: two candidates. This is policy evidence, not real UI FPS.
Qt integration fixture added; Windows build/GUI and Qt tests pending.

## Runtime acceptance
P1 — Build Release, open same long project and compare Fit/detail,
waveforms, linked selection outlines, clip names, keyframes and ruler.
P2 — Enable Follow, play, seek far apart, manually scroll, zoom +/−/Fit;
no disappearance, stale paint, or new follow/transport issue.
P3 — Move/trim/linked split/ripple, Undo/Redo, change tracks and Save/Open;
verify paint reflects committed geometry and drag ghosts are intact.
P4 — Help > Long Project Profiling (5 s), run same 30–60s detail workload
and Fit workload, copy WFS-OPT4.1 lines from start/sample/stop.
At detail zoom clipCandidates should be smaller than clipUniverse when
many clips are outside dirty rows/columns. At Fit it may approach universe.
Index rebuilds should not rise for stable scale/model playback.
P5 — Smoke test short export and Playback across cut, no change to A/V.
Within P1–P5, include a representative dense-keyframe/many-clip project;
record clip/keyframe counts, verify drawing/selection, seek, animation,
Undo/Redo, Save/Open and Preview/Export parity. Do not claim keyframe-specific
optimization beyond the paint changes. Investigate additional bottlenecks
only if evidence warrants it.

Delivery only new/changed application source and build configuration;
exclude docs, tests, log and unchanged files from overlay ZIP.
