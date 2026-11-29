# OPT-2 baseline review - 2026-11-29

Status: supplied comparison files inspected; no runtime patch in this checkpoint.
Source examined: 5902da64e93a0672db2ade4430476aa87a9055c0 on
feature/b4.3.3-gaussian-glow-filled. OPT-1 acceptance remains unchanged.
OPT-2 is not accepted as complete.

## Inputs and scope

The user supplied OPT-2.wfsproject, QSV.mp4, and
FormatFactory Screen Record20261129_162038.mp4.
Only derived observations are recorded here. The project, media, extracted
frames, local source paths and screen recordings are not published to GitHub.

The project is schema v7. Its active Timeline contains linked Video and Audio
clips at 0..28467 ms and one Spectrum clip at 0..28465 ms. The ruler duration
is 60000 ms, not the scheduled export duration. The Spectrum clip's own
properties select VisualMode=0 (Vertical Bars), 64 columns, position 50/78,
scale 72, opacity 92, gradient color, and thickness 75. PeakHoldEnabled,
GlowPercent and GradientSpeed are zero. The Overlay track is empty and no
clip animation is present. The global effects VisualMode=1 is not the active
Timeline clip's mode; do not substitute global defaults for clip properties.

The original source video is referenced by the project, not embedded or
supplied as a separate original in this set. QSV.mp4 already contains the
composite. It must not be used as an original input to rerender this project.

## File integrity and coverage

- QSV.mp4: H.264, 1920x1080, 30 fps, 855 frames, 28.500 s; AAC stereo 48 kHz,
  audio duration 28.500 s. Full video and audio decoding returned exit 0 with
  an empty error log. This is file validation, not a new application export.
- Screen recording: H.264, 1420x776, 24 fps, 822 frames, 34.250 s; AAC stereo
  44.1 kHz. Full video and audio decoding returned exit 0 with no logged error.
- The 28.500 s output is consistent with rounding 28.467 s up to a whole
  30-fps frame count. A 60-second ruler does not imply a 60-second export.
- This set covers one Bars layer and Hybrid GPU Preview. It does not validate
  Peak Hold, animated gradients, glow, other Spectrum modes, overlays,
  multiple effect layers, CPU Preview or output rates other than 30 fps.

## Method and limits

Decode both videos. Inspect the full UI to identify Play/Pause, Playhead and
renderer state. Crop the Preview stage at approximately x=344, y=50,
width=704, height=396. Compare it with the export resized to the same size.
Use the visible Timeline ruler/Playhead and matching background scenes, not
an assumption that recording time equals project time. Approximate example
pairs are recording 9.00 s / project 8.00 s, recording 12.00 s / project
11.03 s, and recording 16.00 s / project 14.97 s.

These are approximate time matches: UI updates, frame presentation, resizing
and lossy recording introduce uncertainty. Do not treat paired screenshots
as bit-exact renderer tests or infer a fixed amplitude correction from them.
No Windows application run, Qt build, source rerender, color calibration or
hardware performance benchmark was performed during this review.

## Observed results

### 1. Basic placement is broadly consistent; Bars response differs

The inspected pairs have broadly matching baseline, width, position and
cyan/blue/purple gradient direction. There is no obvious gross layout change
in this sample. At approximately project 8 seconds, the low-frequency bar
height distribution differs visibly between Preview and export. Other
inspected pairs also differ in instantaneous bar heights.

This establishes a practical consistency issue to investigate, not a proof
that either renderer's amplitude is universally too high or too low. It does
not establish calibrated color equality. This sample has glow disabled.

### 2. Pause is visually stable in the inspected interval

Between approximately recording 17 and 21 seconds, the inspected Preview
region remains unchanged with the Playhead near 15.8 seconds. This sample
does not reproduce a continuously moving Bars display during that pause.
It does not establish pause behavior for overlays or other modes.

### 3. Seek can temporarily show an old scene at a new Playhead

At recording 23.00 seconds, the UI displays project 00:00:00 and the Playhead
is at the start, while Preview still shows the later red-wall scene, matching
roughly source/export 15.8 seconds. Loading/black frames are also visible
around the seek/replay sequence before playback restarts.

This is an observed transient during scrubbing/restart, not a demonstrated
permanent stall. Preserve a distinction between the requested position and
the decoded/presented frame that has actually reached that position.

### 4. Do not confuse capture fps with Preview or export throughput

The recording is 24 fps. During sampled active playback, its on-screen HUD
shows Hybrid GPU / D3D11 active, fallback/errors 0, and examples of Preview
FPS around 6.5, 6.9 and 8.9. The high HUD reading during a seek burst is not a
steady-playback benchmark. Screen capture overhead and machine load are not
controlled, so these observations do not establish uncaptured Preview speed
or identify a hardware/driver cause. The previous ~19 fps export throughput
is a different measurement.

### 5. Audio helps alignment but cannot isolate an application A/V defect

Decoded mono 16-kHz audio was compared with normalized cross-correlation,
excluding silent reference windows. One-second excerpts starting at recording
2, 4, 6, 8, 10, 12 and 14 seconds match export audio at approximately recording
time minus 0.57931 seconds, with correlations about 0.98..1.00. Replay excerpts
at 24, 26 and 28 seconds match roughly recording time minus 23.50594 seconds.

Audio-aligned time and the visible Playhead/background are not interchangeable.
For example, recording 9 s contains audio matching export ~8.42 s while the
visible Timeline is near 8.0 s. At recording 26 s, audio matches ~2.49 s while
the visible Timeline is near 1.2 s. The capture and application contributions
cannot be separated from these files alone. Do not change export audio offsets
or declare an application-only A/V bug based solely on this capture.

## Source-backed interpretation

At the pinned source, mainwindow.cpp sets motionTimer to 16 ms and applies
fixed response coefficients on delivered ticks. timelineplayback.cpp samples
Timeline Spectrum on a nominal 50-ms elapsed-clock gate while playing.
In contrast, timelineexportframes.h updates Spectrum once per output frame
and applies response(rate,30), normalized to output fps. Independent input
sampling and smoothing cadence are concrete code differences consistent with
the observed mismatch; their individual contributions are not yet measured.

TimelinePlayback::tick() leaves Waiting after player->position() is within
100 ms of the target. That transition does not check the received video
frame's presentation timestamp. This is a specific place to investigate for
seek readiness; source inspection alone does not prove the complete cause
of the recorded transient.

## First implementation priorities within OPT-2

1. Establish shared Timeline-time sampling and response/state rules for
   Spectrum, including clip start, pause, seek and replay. Merely changing a
   timer interval or copying one coefficient is insufficient.
2. Validate seek completion against the relevant received/presented frame,
   with appropriate handling of stale callbacks, frame timing and loading.
   Do not regress the existing native Preview path or hide mismatches by
   forcing CPU Preview.
3. Compare the same sample after the scoped change, then expand acceptance
   to Peak Hold, other modes, layers, animation and overlays. Preserve the
   tested bounded decoder transport, CPU/QSV export, Cancel and atomic save.

No additional user benchmark or reupload is required to establish this baseline.
This checkpoint changes documentation only; no rebuild is necessary for it.
