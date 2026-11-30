# OPT-2 - Brief boundary Loading and always-on Snap

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Base: ed81da23fdceb71ccdb7bacb98d11e2112ee0a65
Earlier accepted rollback runtime: 0ff628ea3a7c865ef4063f949b25094d57429615
Status: this intermediate runtime FAILED reported transition validation;
superseded by accepted Running Handoff Clock Recovery fc7ebe863180fb0f2db87015a3598084a8870456.
The retained boundary hold and always-on Snap are accepted within fc7ebe8's
six-item user checklist, not retroactively on 3d4f391. See OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY_ACCEPTANCE_2026-11-30.md.
Published runtime: 3d4f391205ed57ee88667bfd57af673f285db6d0
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/63ec310edaa6d2732af242175b6958128dc73e5c.zip
Exact eight-file Git tree/blob identities verified; binary ZIP generated
by GitHub on request, not downloaded in assistant environment.

User accepted all seven prior overlap/thin-border items but reported a
brief Loading flash at the boundary, and requested Snap always on with
the button hidden. See OPT2_TIMELINE_OVERLAP_ACCEPTANCE_2026-11-30.md.

## Scope

- Natural running Media-to-Media boundary only: before clearing the
  outgoing image/effect state, render a one-off Qt composite snapshot
  capped at 960x540. Use the existing video transform, overlay and
  Spectrum painters; no new GPU readback or per-frame copying, decoder
  or normal paint-path changes. The Qt snapshot is not a pixel-exact
  capture of the native GPU surface; size/antialiasing/HUD can differ.
- Keep that independent image only during Waiting for up to 400ms
  measured from capture completion. Paint it in place of the black
  Loading frame. A context-bound single shot repaints on expiry; paint
  independently checks the deadline. Do not renew the hold on retries.
  Clear on valid incoming image release, Pause, explicit Seek, new
  request, gap, end or failure. Missing outgoing image uses old Loading
  behavior. Never set videoImage or committed PTS from the snapshot.
- Preserve existing strict paused gate, running catch-up, retry count,
  load deadline, project time/audio suspension and actual incoming
  image-commit verification. This masks a short presentation flash; it
  is NOT source prefetch, frame-perfect or gapless switching, nor
  measured lower decoding latency. Longer waits still show Loading.
  A short outgoing still and temporarily paused audio may be perceptible;
  snapshot work also has a one-off CPU cost. Native window hide/show
  compositor behavior needs Windows testing.
- Snap always enabled for mouse Move/Trim, retain 8px threshold, existing
  target priorities, valid/linked placement, alignment guides and exact
  numeric edits. Remove the toolbar button and setter/flag. Shift still
  temporarily bypasses snapping, including on release. No schema change.
- Preserve thin clip edges and previous Spectrum/Glow, NV12, exporter,
  video plan, committed-image gate and native steady-state paths.

## Verification

Exact standalone boundary policy and test blobs:
4677cc40e1e8832a84646a33719f5235af44a854
bfe438151f69cc6dcfd89562d282aa76abf58a81
C++17 optimized warnings-as-errors: 4,064 checks PASS.
ASan/UBSan: 4,064 checks PASS. Tests cover eligibility combinations and
hold visibility/time boundaries including invalid/extreme elapsed times.
These tests do not execute Qt painting, timers, transition/audio state or
mouse gestures. Updated existing Qt clip test to cover default snap,
Shift bypass and exact numeric edits; not executed (Qt SDK unavailable).
No Windows build or performance test performed by assistant.

## Windows checklist (historical intermediate candidate)

1. Play through adjoining and overlapping video clips: no black Loading
   flash on short transitions, correct incoming clip, no persistent wait.
   A short frozen outgoing frame may occur; long waits may show Loading.
2. Pause/seek while switching, seek to 0 and boundaries, resume. Verify
   correct paused image in both Hybrid GPU and CPU fallback, real gaps
   and end remain black/status as before, no stale frame after a seek.
3. Repeat with Spectrum/Edge Glow/Bokeh or keyframed video, check obvious
   A/V alignment. Report if freeze/black flash remains; WFS-SEEK and
   WFS-PREVIEW boundary-hold-start logs if needed. No recording required.
4. Snap button absent; Move/Trim snaps to Playhead/other clip edges;
   hold Shift through release for temporary bypass, numeric edits exact,
   thin borders and Undo/Redo unchanged. No repeat Glow benchmarks.

## Running clip handoff clock recovery candidate (2026-11-30)

User rejected the 3d4f391 transition result: first two cold plays stuck
at the upper/lower clip boundary; after scrubbing, brief Loading remained.
Trace at Timeline 28467ms, target source 1614ms: running prime with no
committed image at wait 155ms, two retries, 201 committed images after
7167ms while Timeline stayed frozen and player reached 7383ms. Manual
paused seek then committed the correct 1600000us frame at 253ms. See
OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY.md. New candidate fc7ebe863180fb0f2db87015a3598084a8870456:
350ms exact-seek grace before running prime; fresh committed known-PTS
frame lag up to 100ms from frame end, still within prior 250ms forward
window and half-open segment bounds. Strict paused gate unchanged.
Measure retry grace from actual prime; after two failed retries, stop
running and perform original-target paused seek within existing deadline.
Do not call fallback an automatic transition pass. Same-target scrub can
interrupt moving wait. No decoder prefetch, GPU readback, or unconditional
unlock. 400ms hold and always-on Snap retained from previous candidate;
Snap not separately confirmed in this report. Exact standalone policy
and test blobs verified: 342,938 checks PASS optimized and ASan/UBSan.
No assistant-run Qt or Windows build/playback. Latest accepted runtime
remains 0ff628e. Verify cold transitions twice before scrubbing, then warm
transition and paused seek; report trace if needed. Delivery-only archive
ea89fc9233144bf9eeb0cf886f44888a3c58957e contains exactly three runtime files relative to 3d4f391:
timelineplayback.cpp/.h and timelinepreviewseek.h. Do not merge delivery
tree. Full OPT-2 remains open; no claim of gapless playback.

## Running Handoff Clock Recovery acceptance (2026-11-30)

User explicitly confirms all six final Windows checklist items on
fc7ebe863180fb0f2db87015a3598084a8870456. See OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY_ACCEPTANCE_2026-11-30.md.
Both Cold Playback runs, Warm Playback, no persistent Loading/manual
Playhead intervention, boundary Pause/Seek/Resume and always-on Snap
with hidden button and Shift bypass passed by user report. The earlier
3d4f391 transition failure remains historical, not retroactively accepted.
Freeze fc7ebe8 as latest accepted runtime/rollback; 0ff628e remains the
previous accepted overlap/thin-border checkpoint. Preserve the 350ms
exact-seek grace, bounded 100ms frame-lag/250ms forward recovery, retry
and exhaustion handling, strict paused gate, 400ms independent boundary
hold and always-on Snap. No new measured latency, A/V offset, FPS, GPU
or pixel data; no gapless/frame-exact claim or assistant-run Qt/Windows
test. Historic 342,938 recovery and 4,064 hold policy checks unchanged.
Documentation only. No new ZIP, rebuild or repeated checklist needed.
Full OPT-2 remains open; review remaining visual, keyframe/animation/A/V
and final export/transport/cancel/validation/safe-saving criteria when
user authorizes next work. Reuse prior evidence and target gaps only.
