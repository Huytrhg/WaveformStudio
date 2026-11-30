# OPT-2 - Timeline overlap handoff and thin clip borders

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Base: c5c9782673a4b493661a06cb371db6b5c755dc80
Earlier accepted rollback: 69c4a3f09f1718b5e5daa5bb9c1f4c5081613e45
Status: ACCEPTED for all seven final user checklist items; brief Loading remains.
Accepted runtime: 0ff628ea3a7c865ef4063f949b25094d57429615
See OPT2_TIMELINE_OVERLAP_ACCEPTANCE_2026-11-30.md.
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/118a08d6c2cfcf7f50f71ae41a86b76634bf42fe.zip
GitHub archive generated on request; exact tree/blob identities verified,
not a locally downloaded binary ZIP.

## User report and source audit

Two overlapping Video clips: when the playhead reaches the end of the upper
clip at about 12s, Playback remains at "Loading Timeline clip", with the
lower source identified in the Preview header. Moving the playhead beyond
that point reveals the lower clip. User also asks to make both vertical
clip edges as thin as the top/bottom edges.

WfsVideoPlan already uses half-open intervals, topmost visible track wins,
and computes the lower segment sourceIn from its elapsed timeline offset.
Existing test_video_plan covers lower-layer reveal and correct source offset.
No evidence of a scheduling/track-priority error. In TimelinePlayback::tick
the Waiting phase previously used the same fixed-target gate for paused and
running seeks. It started playback immediately if not ready. Multiple
committed frames can overwrite the target image or advance player position
outside its 100ms tolerance; even a valid current image then cannot release
the wait. This is a reproducible policy-level failure, not a confirmed Qt
backend trace from the user machine. Preview PTS pacing, native presentation
and the actual-image commit handshake remain unchanged.

TimelineWidget::paintEvent already draws a rounded 1px outline, then overlays
two separate 4px vertical fillRects. Remove those two decorations, retaining
the original outline (including selected/ghost colors), geometry and trim
hit-testing. No changes to snapping, alignment, clip duration or zoom.

## Scope

- Preserve Gate::ready and all existing paused timestamp checks. New
  readyForPlayback first tries that gate, then permits only a fresh,
  post-issue known-PTS frame corresponding to the actual player position,
  with both position and PTS within 250ms forward of the requested source
  time and before the half-open segment end. No relaxation for paused,
  pre-issue or unknown-PTS frames. The existing strict unknown-PTS fallback
  remains. This running recovery may omit up to 250ms of the beginning of a
  revealed interval; it does not claim frame-perfect or gapless switching.
- Give an exact paused seek 80ms to commit before priming a running decoder.
  While waiting, audio remains suspended; a recovered forward position is
  mapped back to Timeline time and shared audio/effect state at handoff.
  No wall-clock advancement during loading.
- If the running decoder has started and misses the bounded window (or
  reaches EndOfMedia), after 250ms since seek issue retry at the original
  target with a fresh gate generation and cleared image/pacing state, at most
  twice. Retain the original 15s total load deadline and existing failure
  fallback. Pause during a moving wait re-enters the original paused target
  if the strict gate is not ready. Toggle no longer bypasses waiting grace.
  No unconditional unlock, stale-image reuse, change of seek tolerance,
  additional decoder, timer, frame conversion or GPU readback.
- New WFS-SEEK trace events: prime-running-decoder, retry-running-handoff,
  running-handoff-catchup, with last committed PTS and retry count.
- Runtime files: timelinepreviewseek.h, timelineplayback.h,
  timelineplayback.cpp, timelinewidget.cpp. No changes to export, project
  schema, video plan, accepted Spectrum/Glow/Bokeh, NV12, native D3D11,
  existing Qt image conversion/PTS throttling or timeline audio engine.

## Verification

Exact old gate and test source blob identities verified locally before edit:
7498119d6cc6dc9219432d506afce827ce6dee73 and
20bd4d7debb011ae14935083e088b922b4af5bc9.
Exact new tested blobs:
be962dea77d43d55a46e8f8696785e31941de4f3 (gate),
1a7a77a3da9ad5e275fd8a495635de0d618a8d18 (test).
g++ C++17 -O2 -Wall -Wextra -Werror -pedantic: PASS 40,158 checks.
g++ C++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer:
PASS 40,158 checks. Includes old paused regression tests, simulated nonzero
lower clip source offset, coalesced current frame, 24/25/30/50/60fps,
stale generation, unknown/pre-issue PTS, bounded catchup and half-open end.
This exercises the pure gate, not QMediaPlayer, the actual retry loop,
audio sync, or Qt paint. Qt SDK unavailable, no assistant-run Windows build
or actual overlapping media playback. Single-decoder source changes can
still have brief loading; Windows user validation is needed.

## Windows validation (historical candidate checklist)

1. Same overlapping clips as reported, play from before foreground end
   without touching playhead. Verify it continues to lower clip at correct
   source offset; repeat across the next upper clip start and end. Check
   video and audio stay aligned by observation. Brief source load allowed,
   no persistent Loading/manual seek. If still stuck, send WFS-SEEK
   Application Output around begin-new-source/begin-same-source, issuing,
   priming, retries and committed-preview-image-ready; no screen recording.
2. Same-source trimmed overlap and separate files; adjoining clips and
   genuine gaps. Verify neither a wrong source nor a skipped whole interval.
3. Pause/seek exactly at the boundary and to 0, resume; check Hybrid GPU
   and CPU fallback and no old-scene/Loading regression. Optional pause
   during source loading. Keep existing accepted seek path.
4. Check thin left/right outlines for normal and selected clips and
   move/trim/resize, including snapping and existing keyframe markers.
   Hit area unchanged. No exporter rebuild benchmarks required solely for
   this patch; existing OPT-2 final criteria remain open.

## Timeline overlap handoff and thin clip borders acceptance (2026-11-30)

User confirms all seven final checklist items on 0ff628ea3a7c865ef4063f949b25094d57429615.
See OPT2_TIMELINE_OVERLAP_ACCEPTANCE_2026-11-30.md. Persistent Loading/manual-seek issue resolved in reported
cases, thin borders accepted, but brief Loading at clip boundaries remains
and affects perceived smoothness. User requests smoother transitions and
Snap always enabled with button hidden. Acceptance is qualitative, not
measured latency or gapless/frame-exact claim. Latest accepted runtime
0ff628e; previous 69c4a3f. Keep strict paused gate and existing recovery,
trim hit areas, accepted rendering/export paths. Further UX/Snap changes
are a separate scope pending validation. Full OPT-2 remains open.
