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

The subsequent Workspace Interaction Polish retest passed U1-U5 at 85ef2c5, and Timeline Selection & Ripple Delete passed T1-T4 at 21fdc73. See WORKSPACE_INTERACTION_POLISH.md and TIMELINE_SELECTION_RIPPLE_DELETE.md. OPT-3 GPU Export Acceleration is the next planned phase, using accepted 21fdc73 as its baseline; implementation has not started.

## Timeline Selection & Ripple Delete acceptance (2026-12-02)

User confirms T1-T4 PASS on 21fdc737949b5858b50c8af249cdece405c18217, with no additional issue in the report: synchronized Video/Audio selection outline without shrinking the waveform, gap Ripple Delete via context menu and Shift+Delete, linked clip Ripple Delete/Undo/Redo/locked-track protection, and Save/Open plus playback through the edited cut without observed A/V mismatch. Accept this runtime as the latest rollback and starting baseline for the next phase. Workspace U1-U5 remain accepted at 85ef2c5; OPT-2 remains accepted at d43190b. The scope remains same-track ripple plus linked partners, not all-sequence sync-lock ripple. This is user-reported Windows validation, not independent Qt execution, pixel measurement or a new export performance benchmark. No runtime changes or new build package for this acceptance. OPT-3 GPU Export Acceleration is the next planned phase, ready to begin when requested; implementation has not started.
