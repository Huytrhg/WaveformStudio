# OPT-2 - Brief boundary Loading and always-on Snap

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Base: ed81da23fdceb71ccdb7bacb98d11e2112ee0a65
Accepted rollback runtime: 0ff628ea3a7c865ef4063f949b25094d57429615
Status: candidate; Windows validation pending.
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

## Windows checklist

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
