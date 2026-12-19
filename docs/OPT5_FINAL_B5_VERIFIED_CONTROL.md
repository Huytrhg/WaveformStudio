# OPT-5 Final-B5 - verify the intervention, not just its requested environment

## Actual B4 results

Source5775794e1a79297f1bc5bcbf77e8bb631475014e, diagnostic run50493196345. Both diagnostic builds PASS. Windows normal19 exact mismatches, environment control20; Linux12/12. Artifacts17312091662 (Windows) and17312116242 (Linux). The environment-control failures do NOT establish that the AVX2 path was absent.

Qt6.8.3 src/corelib/global/qsimd.cpp tokenizes QT_NO_CPU_FEATURE on spaces, then compares against generated feature strings that themselves begin with a space. No token can match. The Qt upstream fix aab920368bd1c87a29443a7cd58e436aaa4403aa, committed2026-10-27, explicitly documents this defect as QTBUG-150796. Its fix compares name+1. Therefore B4 must not be described as a successful AVX2-disable intervention or used to reject the AVX2 hypothesis. This corrects that potential interpretation in the B4 plan; it does not itself identify the Bokeh raster defect.

Primary sources:
- https://github.com/qt/qtbase/blob/v6.8.3/src/corelib/global/qsimd.cpp
- https://github.com/qt/qtbase/blob/v6.8.3/src/corelib/global/qsimd_x86.cpp
- https://github.com/qt/qtbase/commit/aab920368bd1c87a29443a7cd58e436aaa4403aa

## New isolated experiment

Only tests/bokehdiag links Qt6::CorePrivate, restricted to Qt6.8.3 x86-64. A launcher reads the actual Qt CPU feature mask. Normal and QT_NO_CPU_FEATURE processes report the effective AVX2 bit without modifying it. A third process explicitly clears only that bit, before QGuiApplication, images, painters and workers, and verifies the before/after XOR, qCpuHasFeature result and unchanged mask after all tests. Missing AVX2, compiler-required AVX2 or invalid control setup is an error, not a pass. The original diagnostic assertions remain byte-exact and every mismatch still fails.

This private diagnostic is NOT linked to WaveformStudio or the existing regression/integration targets. No application code, original preflight, tolerance, case, normal regression environment or default is changed. The verified-control result cannot pardon a failing normal-dispatch result. New CI evidence pending at this checkpoint.

## Separate integrated result

B3 sourceb597810, integrated run50492745353, both Windows155798805140 and Ubuntu155798805347 passed full Release app build, complete project regression and actual Export worker integration. Production/parity code was unchanged from B2, while the independent B3 diagnostic failed. A green integrated run alone is therefore NOT proof of a fixed backend or Final acceptance. Retain accepted runtime291ce79; no user long-playback or QSV retest requested for this investigation.
