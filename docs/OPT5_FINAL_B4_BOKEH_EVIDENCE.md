# OPT-5 Final-B4 - B3 evidence and causal CPU-dispatch control

## Retrieved evidence, not a fixed build

Source b597810e0228afd489bd33c8e147d4b9a9699732, diagnostic run 50492745411. Both diagnostic Release builds succeeded. Windows job155798805123 reported21 exact mismatches; Linux job155798804863 reported12. Original integrated CI remains a separate gate.

On both platforms the added 1080p/4K fixtures find exact repeatability failures for Format_RGBA8888 + CompositionMode_Source, including repeated rendering from a precomputed fixed particle vector. Each draw restores every initial byte on the same canvas allocation and checks that the sprite SHA and destination pointer remain unchanged. Thus destination-allocation differences and changing motion input do not explain these fixed-command repeats. QPicture recordings of Reference/candidate/frozen routes have identical serialized bytes within each platform/fixture; this is corroboration on the recording engine, not a claim that the recording engine is raster.

All tested SourceOver fixtures on RGBA8888 and ARGB32_Premultiplied, plus Source on ARGB32_Premultiplied, were byte-exact. Windows Reference/Reference itself failed at1080p and4K. Linux Reference/Reference happened to repeat, but Reference/candidate and frozen/frozen differed. The unchanged preflight also varies with executable/call layout: all four rows fail case10 in the standalone Linux executable, unlike the earlier full project regression. This is evidence against treating the issue as Windows-only application motion arithmetic.

## Primary-source inspection and bounded hypothesis

Qt tag v6.8.3, src/gui/painting/qdrawhelper_avx2.cpp, comp_func_Source_rgb64_avx2 uses interpolate65535 for alignment prologue/tail and INTERPOLATE_PIXEL_RGB64_AVX2 for the four-pixel body. src/gui/painting/qrgba64_p.h shows separate rounding of the two products in the former; the AVX2 body adds products before rounding. These need not yield identical16-bit channels. The generic64-bit raster path uses an intermediate buffer, so identical image storage does not constrain the alignment of that buffer. This is a source-supported mechanism consistent with the observed byte deltas, not yet a traced instruction-level root cause for each pixel.

## New control

The diagnostic workflow runs the same freshly built executable normally, then in a separate process with QT_NO_CPU_FEATURE=avx2. The normal run retains its failure status; the control runs even after that failure and has its own exact assertions/log. This environment is scoped ONLY to the second standalone diagnostic step. No application code, normal CI environment, production renderer, pixel comparator, test case, route or default is changed. A passing control cannot make a failing normal run green. Both logs are retained separately. This checkpoint does not claim that disabling AVX2 is an acceptable production fix.

Next decision must use the actual control results. Do not lower tolerances, discard Source cases, claim all pixel parity passed, or request repeated user long-playback/QSV tests for this synthetic backend failure.
