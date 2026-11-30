# OPT-2 - Running clip handoff clock recovery

Date: 2026-11-30 (Asia/Ho_Chi_Minh)
Base: 75a816a0c99cee9c2fd36f8650a995d49ef8edd5
Earlier accepted runtime / rollback: 0ff628ea3a7c865ef4063f949b25094d57429615
Previous candidate: 3d4f391205ed57ee88667bfd57af673f285db6d0 (transition rejected)
Accepted runtime: fc7ebe863180fb0f2db87015a3598084a8870456
Delivery-only archive: https://github.com/Huytrhg/WaveformStudio/archive/ea89fc9233144bf9eeb0cf886f44888a3c58957e.zip
Exact three-file Git tree/blob identities verified against prior candidate;
GitHub-generated ZIP not downloaded locally.
Status: ACCEPTED by user on 2026-11-30 for all six final checklist items,
including always-on Snap. See OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY_ACCEPTANCE_2026-11-30.md.

## Historical failure evidence (3d4f391)

User reports first and second cold plays stop at upper clip end with Loading;
after scrubbing into the lower clip, then back, playback still briefly
stalls/loads at the boundary but continues. Application Output:
- Timeline 28467ms, requested incoming source time 1614ms, duration 267306ms.
- prime-running-decoder at wait 155ms with zero committed images. Raw frame
  start 1600000us/end 1616667us (about 60fps) while player already 1813ms.
- Loading paint has committed image 1766667us; later retries at wait 551ms
  and 1147ms. After 7167ms, player 7383ms, 201 committed images and
  Timeline still 28467ms, retries exhausted. Decoder is delivering images;
  it is the release condition that remains false, not a missing video.
- After user intervention: begin-same-source, running=false, seek to
  1614ms, committed image 1600000us, image-ready at wait 253ms. Blank=false
  and Qt presentation follows. No new measured A/V offsets or decode latency
  beyond this trace. Different log lines are not necessarily simultaneous.

## Code diagnosis

The previous running grace was 80ms after seek issue. A cold paused seek can
take longer (reported successful paused wait 253ms), so starting the decoder
before the target image arrives allows player time to outrun the requested
position. Preview pacing commits at roughly 30fps even for 60fps video.
The prior running gate required current player time to fall inside the
committed frame interval or an immediate future frame, so normal
clock/commit skew can prevent release. The 250ms forward bound is then
exceeded; after two retries the old code continues playing behind Loading.
The 400ms presentation snapshot does not fix these conditions.
These are concrete trace/source-backed failure mechanisms, not a claim
that all driver/backend timing is understood.

## Changes

- Give exact paused seek up to 350ms after issue before running prime.
  Release immediately if strict gate succeeds; no fixed 350ms delay on
  success. Preserve strict paused gate and 250ms paused priming unchanged.
- For fresh post-issue known-PTS running frames only, permit committed frame
  end up to 100ms behind player position, and permit a preceding frame
  that actually covers the requested target. Still require original 250ms
  forward bound on both PTS and player, half-open segment end, generation
  and expected source checks. Preserve existing strict/unknown-PTS path;
  no arbitrary multi-second catch-up or position-only release. Running
  recovery maps to actual player position as before, may omit a bounded
  initial interval. This is not frame-exact switching.
- Retry grace measured from actual running prime, not seek issue. After
  a missed window/EndOfMedia and 250ms prime grace, retry at original target
  up to twice with cleared image and new gate generation. If exhausted,
  pause Timeline/audio, clear boundary snapshot, surface status message,
  and re-enter exact paused seek at same boundary. Retain original 15s
  total deadline. No silent advance over the lower clip, no endless
  moving decoder behind a frozen Timeline. User may press Play if fallback
  succeeds; fallback itself is a failure of automatic transition.
- Same-target scrub interrupts a moving wait; Play during paused priming
  re-enters exact target instead of inheriting moving clock. Add seek/prime
  ages and running-handoff-exhausted-paused trace. No new video conversions.
- Three runtime files only: timelinepreviewseek.h, timelineplayback.cpp/.h.
  Preserve 400ms independent boundary snapshot and always-on Snap from
  previous candidate (transition rejected), prior thin borders, VideoPlan,
  image commit/native GPU/NV12, Spectrum, effect and export code.

## Verification

Original gate/test blobs verified against HEAD:
be962dea77d43d55a46e8f8696785e31941de4f3 and
1a7a77a3da9ad5e275fd8a495635de0d618a8d18.
Exact modified standalone gate/test blobs:
ea5a7286fec10a030414247aead441f2d9828d40 and
8a7cb7286b3107efc570540728f7039d873c533e.
g++ C++17 -O2 -Wall -Wextra -Werror -pedantic: PASS 342,938 checks.
g++ C++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer:
PASS 342,938 checks. Includes original 40,158 checks, reported target
and successful paused frame, synthetic pairing of nearby paced frame and
player clock (not presented as exact simultaneous observation), 24/25/30/
50/60fps offset matrix, grace/retry/exhaustion decisions and stale/unknown
frame/segment bounds. Tests exercise pure policy, not Qt transport,
actual audio, paint, native GPU or Windows. Qt SDK unavailable.

## Windows validation plan (historical candidate instructions)

1. Cold test: close app, rebuild Release, reopen same project and play from
   before upper clip end without scrubbing lower clip first. Repeat twice.
   Automatic transition must succeed, correct lower source offset and
   continuing Playhead; no manual seek or exhausted-paused fallback.
2. Warm test: scrub past boundary and back, repeat; check for visible
   Loading/black flash or brief freeze. 400ms snapshot remains bounded;
   do not claim gapless playback. If still slow, provide WFS-SEEK lines
   from begin-new-source to committed-preview-image-ready or exhaustion,
   including seekAgeMs/primeAgeMs. No screen recording.
3. Pause/seek at boundary and 0, Resume; check CPU fallback/Hybrid GPU,
   effects and obvious A/V alignment. Real gaps/end retain prior behavior.
4. Confirm Snap always on, absent button, Shift bypass; only if not already
   verified. No unrelated export or Glow benchmarks.

The user has now supplied the six-item final checklist confirmation.
The exact accepted scope is recorded in OPT2_RUNNING_HANDOFF_CLOCK_RECOVERY_ACCEPTANCE_2026-11-30.md.
Full OPT-2 remains open.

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
