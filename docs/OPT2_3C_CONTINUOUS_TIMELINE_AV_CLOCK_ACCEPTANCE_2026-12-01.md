# OPT-2.3c — Continuous Timeline & A/V Clock acceptance

Date: 2026-12-01 (Asia/Ho_Chi_Minh)
Repository: Huytrhg/WaveformStudio
Development branch: feature/b4.3.3-gaussian-glow-filled
Accepted runtime: 47f8466bce01e963e3ed8b9729582a4067692ddb
Previous accepted rollback: 9d7c58606682754b54093022f56306b9f300ee89
Documentation base HEAD: 9a1dc39b07e7dbe0bafaae1f9d1975addfa4fcb5
Status: ACCEPTED for the reported scope and tested scenarios.

## User acceptance

User's explicit response after analysis of the latest three Play runs:

> OK, tôi thấy video/audio chuyển mượt rồi, có thể nghiệm thu

The user confirms perceived smooth video/audio transitions and authorizes
acceptance. This closes OPT-2.3c, including the integrated bounded standby
stabilization, fresh recovery and clock compensation stack. It does not
assert that every corrective branch succeeded independently or that all
OPT-2 work is finished.

## Actual Windows log evidence

Recounted the supplied Pasted text.txt (577 lines) in this acceptance
turn. 291 WFS-AV clock records: 247 sample, 21 cut-before (18 interior
cuts and three project ends), 15 cut-promoted, three cut-contiguous,
three play-request, two media-ready. 288 snapshots with an audio sink,
all audioError=0. Source paths and raw user media names not included.

| Item | Run 1 | Run 2 | Run 3 |
|---|---:|---:|---:|
| Project end (ms) | 87712 | 87712 | 87712 |
| Elapsed from Play request (ms) | 87824 | 87867 | 87851 |
| Clock records | 96 | 98 | 97 |
| Periodic samples | 82 | 83 | 82 |
| Promotion | 5/5 | 5/5 | 5/5 |
| Contiguous same-source cut | 1/1 | 1/1 | 1/1 |
| Fresh recovery success/attempt | 0/0 | 1/1 | 0/0 |
| Direct detour return success/attempt | 0/0 | 0/1 | 0/0 |
| Audio epochs during playback | 1 | 2 | 3 |
| Rate pulses | 1 | 2 | 2 |
| Fallback | 0 | 0 | 0 |

All 15 cut-promoted snapshots have playerMs equal to mapped sourceMs,
and sourceMs*1000 within the actual committed frame's half-open
[startUs,endUs) interval. All 15 promotions log first-live-frame;
switchMs=1..2, first-live-frame=35..54ms, median43ms. These are
software events, not independently measured screen latency. All
18 interior cuts retain the run's audio epoch. Three audio-start
and three audio-stop events: one sink lifetime per run, stops at
project end. No WFS-HANDOFF rejected/fallback, WFS-AV drift-reset or
compensation-restore-failed. User reports smooth transitions.

| Timeline boundary (ms) | Run 1 | Run 2 | Run 3 |
|---|---|---|---|
| 6750 | Promoted | Promoted | Promoted |
| 13422 | Promoted | Promoted after fresh recovery | Promoted |
| 26289 | Promoted after ordinary correction | Promoted after ordinary correction | Promoted after ordinary correction |
| 36038 | Contiguous | Contiguous | Contiguous |
| 51172 | Promoted | Promoted | Promoted |
| 56639 | Promoted after ordinary correction | Promoted after ordinary correction | Promoted after ordinary correction |

Compared with the previous 84828b4 trace of the same project, 14/15
promotions and one fallback/one boundary audio reset became 15/15 and
zero fallback/reset. The intermittent failure means this is not a
controlled proof of universal reliability or of causation by the detour.

## Recovery evidence and explicit limitation

Run2 timeline13422ms / original source target15600ms:
- Reused standby image-ready age465ms, exact PTS15600000us.
- At age641ms, playerMs15600 but sinkPTS15633333us; correction1
  starts frame-detour to15515ms, budget1120ms.
- Outward verified after49ms: player15515, frame interval
  [15500000,15533333)us, excludes original target. Return request
  issued at approx690ms overall attempt age.
- At firstAge1400ms reused-correction-timeout; no verified target
  promotion after the return. Fresh recovery begins, remaining1587ms,
  budget1361ms; teardown/open request19ms.
- New decoder image-ready age489ms; promotion-ready age569ms,
  quiet79ms, player15600, PTS15600000us, recovery=true, frameDetour=false.
  Overall estimated elapsed1969ms from original preload attempt.
- Promotion at the original timeline boundary, switch1ms and
  first-live-frame37ms. Audio epoch2 retained across it.

This verifies the outward detour gate, bounded escalation and successful
fresh recovery in real playback. Direct outward-return stabilization
is NOT independently validated; it timed out once. The integrated stack
is accepted because exact promotion and perceptual continuity succeeded
without fallback. Preserve strict gates and bounded safe fallback;
do not widen tolerance or force further decoder changes merely to
obtain frameDetour=true. Earlier backend-cause hypotheses remain
unproven. No detour image should be counted as a displayed target frame.

## Clock compensation

All five logged rate pulses return to1x with rateRequested=true and
reason=policy-stop; no audio epoch change during any pulse. Values
below are software offsets (ms), end is last sampled policy evidence:

| Run / cut ms | Raw start | Raw end | Conservative lead start | Conservative lead end | Pulse duration ms |
|---|---:|---:|---:|---:|---:|
| 1 / 56639 | 105 | 43 | 71 | -24.567 | 2132 |
| 2 / 6750 | 118 | 50 | 51.033 | -16.8 | 1105 |
| 2 / 56639 | 85 | 50 | 51 | -17.034 | 1305 |
| 3 / 13422 | 118 | 52 | 51.334 | -15.333 | 1105 |
| 3 / 56639 | 83 | 26 | 49.5 | -8.334 | 1111 |

Ten other armed observations end without requesting rate change.
Raw sampled audio-minus-Timeline offsets range -99..+181ms over
the three runs, including transient +181ms during an active pulse.
These software observations plus the user's subjective confirmation
support the acceptance; no claim of measured physical A/V alignment,
no independent/master clock implemented, and no changed drift threshold.

## Acceptance and follow-on

- OPT-2.3c ACCEPTED; freeze 47f8466 as latest accepted rollback.
  9d7c586 remains earlier accepted OPT-2.3b, not the current rollback.
- Exact promotion, ordinary stabilization, integrated fresh recovery,
  bounded compensation and audio sink continuity pass for the supplied
  runs. Direct detour-return success is an explicit residual validation
  limitation, not an open requirement to keep fixing this project.
- Preserve prior accepted Indexed Proxy / Instant Seek, transport, snap,
  keyframes/animation/A/V and renderer/export behavior. This log tests
  continuous playback, not a fresh comprehensive scrub/seek, renderer,
  export, RAM, stress or release matrix. Historical pure C++ checks
  remain as previously reported, not rerun for acceptance. No assistant
  Qt/Windows build or additional runtime test claimed.
- Documentation-only acceptance: the entire non-docs tree at base HEAD
  was verified identical to runtime 47f8466. No code, test, build,
  project-schema, root Waveform Lines Doc.md, NV12, proxy or render
  changes. No new overlay ZIP or user rebuild.
- Next item Automatic Proxy Preparation & Status, previously authorized
  and deferred until decoder recovery. Review actual import/project
  lifecycle and proxy store queue, bounded background work and visible
  status before any scoped runtime change. Keep latest accepted runtime
  frozen until the new item is independently validated.
- Final OPT-2.3d and remaining OPT-2 Preview / Export Consistency exit
  criteria are still open. Do not mark full OPT-2 accepted, skip its
  outstanding checks, or begin OPT-3 merely from this acceptance.
