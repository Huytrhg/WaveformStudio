# OPT-4.3b.2a — Keyframe Timing Preservation

Runtime 7169a6d26cf31b5c2f74b86c8952f586151f2e8a; UI baseline 5fafedd (K1–K5 user PASS; Build unconfirmed). Full earlier accepted rollback 10b0b63. P6 remains open.

User reported Split repeats animation on the right segment and Trim rescales keyframe time. The accompanying log has 40 samples in 192255 ms, 12 clips, 30 stored keys at stop; 1485 paints, 15678 universe, 8478 candidates, 9264004300 total paint ns and 22027100 max paint ns. At 135–140 seconds the counts changed from 10 clips/18 keys to 12/30, consistent with copying animation but not a direct event proof. The test project is still small relative to P6's suggested many-clips/keyframes workload.

Root cause: legacy key positions are normalized to clip duration; Split copied both original curves and Trim changed duration with no time reframe.

Fix:
- Reframe edited curves to signed fixed clip-local ticks (10000 ticks/ms); exact rational conversion from existing normalized integer position times old duration, no millisecond rounding drift. Shift by head change, not by move, keep original outgoing interpolation.
- Split partitions the visible window and keeps independent value copies including hidden off-window keys to preserve Smooth/Hold interpolation and permit trim extension; boundary key can appear at both touching ends. No repeated animation in right child. Hidden keys count toward the existing per-curve 256-key limit. Reset still removes the entire property curve. Do not claim physical deduplication or reduced storage.
- Both mouse trim edges and duration property edit, both selections of linked A/V, split tool and split command, main timeline markers, Effect Controls navigation, visible diagnostics and shared Video/Effect evaluation use time-preserving behavior.
- Existing fade/wipe and audio-fade split/trim policy unchanged. Duplicate intentionally copies animation; move preserves local timing.
- Read old project schemas as before; write version 8 if anchored curves are present. Older runtime rejects version 8. Legacy projects previously saved after wrong rescaling cannot reconstruct unknown intended original timing. Save As before testing.
- Profiling keyframes now means visible keys; storedKeyframes includes hidden keys; exact split-boundary key can count twice.

Verification: exact Git blob identities of timelineanimation.h, animationeditorpolicy.h and test_keyframe_timing.cpp matched locally compiled inputs. 259487 standalone C++ checks PASS in optimized and ASan/UBSan builds. Qt integration fixtures added for split, trim, linked audio-selected split and version-8 round trip; not run. No Qt/Windows build or real Preview/Export validation in this environment.

Delivery: eight changed build files only at https://github.com/Huytrhg/WaveformStudio/archive/acf3e89e4fa531049872a20c1aff82615565972c.zip ; GitHub archive tree verified against runtime, archive binary not independently downloaded. No docs/tests in overlay; no CMakeLists changes. Apply over 5fafedd, not 10b0b63. Never merge overlay tree.

Retest:
- H1 split after last key, before first and between keys, including exact key and linked Audio selection; no repeated animation, continuity.
- H2 trim both ends shorter/longer, numeric duration, reopen Effect Controls, original positions retained and hidden keys reappear when extending.
- H3 edit child independently, move/duplicate, Undo/Redo, Save As/Open, verify old projects remain readable and new v8 loads.
- H4 Video and Effect Linear/Smooth/Hold, Playback/Follow, short Preview/Export parity, existing transitions and linked A/V.
- Then repeat P6 profiling with representative many clips/keyframes; include actual keyframes and storedKeyframes counters. No OPT-4.4 before closure. 
