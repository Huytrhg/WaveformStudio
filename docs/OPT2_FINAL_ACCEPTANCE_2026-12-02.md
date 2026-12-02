# OPT-2 — Final acceptance

Date: 2026-12-02 (Asia/Ho_Chi_Minh)
Accepted runtime: d43190b8389e768dd99eed1d5662ede487f7cfb0
Previous accepted transport checkpoint: d1e8163577b8be8acd895c2cd413196ba757cfe3
Status: OPT-2 complete for the agreed validation scope; OPT-3 not started.

The user previously accepted OPT-2.3d D1-D6 and P1-P6 Preview / Export
Consistency at d1e8163, with an explicit reservation on Waveform Lines.
The Lines shape, controls, and persistence passed L1-L4/L6 at e674dbb.
At d9a6b38, Gradient, QSV consistency and persistence / Bars / Filled
smoke checks passed L5c/d/e; motion stutter and unwanted near-silent
bumps still required a fix.

## Final user report at d43190b

| Check | User result |
|---|---|
| R1 — Silence returns Lines to the baseline | PASS |
| R2 — Bump response suits quiet and loud music | PASS |
| R3 — Smooth Preview at Lines Neon 1.0x | PASS |
| R4 — Smooth Preview at Lines Neon 3.0x and 5.0x | PASS |
| R5 — QSV Export matches Preview in visual and audio response | PASS |

User reports the result is good and requests five small workspace
interaction refinements. These are additional usability requests,
not a reopened Lines renderer/performance issue. No new Windows FPS,
timing profile or encoder benchmark was supplied. The acceptance is
based on the reported user tests, not independent Windows execution
or universal media/pixel-equivalence guarantees.

Freeze d43190b as the accepted rollback for OPT-2, preserving the
earlier accepted d1e8163 transport checkpoint. No change to the
original Waveform Lines Doc.md; the accepted RMS adaptation is
described in OPT2_WAVEFORM_LINES_AUDIO_REACTIVE.md.

Next, complete the requested Workspace Interaction Polish retest
(see WORKSPACE_INTERACTION_POLISH.md). OPT-3 GPU Export Acceleration remains a planned next
optimization phase; do not imply it has started or is already accepted.
