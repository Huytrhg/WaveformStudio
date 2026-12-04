# OPT-4.3a.1 — Follow Playhead Recovery

Baseline/runtime: `6c78774` (delivery/opt4.3a-fit-follow).

## Runtime report

- Z1 Progressive Zoom / minute ruler: PASS (user report).
- Z2 Fit Timeline / Save/Open: PASS (user report).
- Z3 Follow Playhead / manual scroll: FAIL (user report).
- Z4 Editing / playback regression: PASS (user report).
- Baseline Windows build: not confirmed.

WFS-OPT4.3a logs show follow-scroll before a manual-scroll suspension; playback continues without automatic follow recovery. The original implementation also suspends on every Zoom and Fit command until the next Play or an explicit off/on toggle.

## Implementation

- Separate a manual-scroll hold from the existing editing/scrubbing/menu hold.
- Manual actions restart a 2,000 ms monotonic quiet interval. Thumb press, release, and scrollbar actions are covered. A held thumb blocks follow regardless of elapsed time.
- Recovery is evaluated on existing playback UI updates, not a new timer or worker. Follow recovers on the first eligible update at or after two seconds of quiet. Pause, project restore, and user toggle clear the pending hold.
- Zoom and Fit are synchronous view commands and never create a new hold. They preserve a pre-existing manual quiet interval or edit hold. The next playback UI update uses the new scale. Fit remains one-shot.
- Programmatic scrollbar changes remain independent of user-action signals; no seek or edit is emitted.
- Existing Timeline interaction protection is retained: edits, scrubbing and menus still suspend until Play or off/on, and a later scroll cannot downgrade that protection.
- New follow diagnostics use `WFS-OPT4.3a.1`; the existing `WFS-OPT4.3a zoom` and `fit` diagnostics are unchanged.

## Verification

New/updated Qt tests in `tests/project/tst_project_persistence.cpp` cover basic follow, repeated manual scroll, stationary held thumb, release grace, toggle off, playback restart, editing hold, programmatic movement, zoom in/out and Fit. Build and actual GUI playback are **pending**.

Build and run on the existing Qt 6.5+ environment:
```
cmake -S . -B build
cmake --build build --config Release --parallel
cmake -S tests/project -B build-project-tests
cmake --build build-project-tests --config Release --parallel
ctest --test-dir build-project-tests -C Release --output-on-failure
```

## Runtime acceptance

F1 — Enable Follow, Play at detail zoom, let playhead cross the viewport edge. Confirm page scroll.
F2 — Scroll horizontally by dragging the scrollbar, track/arrow clicks, or horizontal wheel. Hold the thumb still for >2 s. No auto-scroll while holding; release and stop scrolling for about 2 s, then confirm recovery without Pause/Play. Repeat actions less than 2 s apart; confirm recovery only after the last action.
F3 — While playing, repeatedly zoom +/−, use Fit, then zoom in again. Confirm Follow remains enabled and scrolls when needed, without moving the transport. If Zoom is used while the manual quiet interval is still pending, the remaining interval is preserved.
F4 — Toggle Follow off during manual suspension (must not resume), toggle back on, Pause/Play, cross clip boundary, Save/Open, and recheck editing regression. Confirm the view does not move automatically during trim/move/scrub.

Capture `WFS-OPT4.3a.1` plus `WFS-OPT4.3a` and relevant `WFS-AV` messages. Expected manual sequence: `suspended reason= manual-scroll`, `resumed reason= idle-timeout`, then `follow-scroll` if movement is needed. No suspension reason=zoom or fit. No resume while Follow is disabled.

Do not mark OPT-4.3a accepted until build and runtime verification are recorded.
