# OPT-5 Final-B6 results / B6a Windows build retry

## Verified B6 evidence

Tested commit 49cd533510dcb39a242f93a7425bd4020e61cc7f, run 50495247944. Results are from actual hosted job logs, not arithmetic predictions.

| Job | Result | Interpretation |
|---|---|---|
| Ubuntu 24.04 source A/B (155806469495) | PASS | Same test executables with unmodified and patched QtBase v6.8.3, AVX2 active in all runs. |
| Windows 2022 source A/B (155806469277) | Build FAIL | Unmodified QtBase fails compiling qwindowswindow.cpp; no patched test executed. |
| Ubuntu stock Qt 6.8.3 (155806469521) | Exact FAIL | 4862/10240 raster cases fail per repeat; Bokeh failures 10,10,10. |
| Ubuntu stock Qt 6.11.3 (155806469592) | Exact FAIL | Same raster counts; Bokeh failures 10,10,10. |
| Ubuntu stock Qt 6.12.0 (155806469515) | Exact FAIL | Same raster counts; Bokeh failures 12,12,12. |
| Windows stock Qt 6.8.3 (155806469524) | Exact FAIL | Same raster counts; Bokeh failures 21,23,13. |
| Windows stock Qt 6.11.3 / 6.12.0 (155806469543 / 155806469714) | Install FAIL | aqt 3.3.0 fails locating Updates.xml. No raster result. |

Ubuntu source A/B: all three baseline processes show 4862/10240 raster failures, 10 Bokeh exact failures; all three patched processes show zero raster failures and zero Bokeh exact failures. Original four sizes and additional 88 comparison suite pass with normal dispatch. QtCore mask stays 0x800000007affffff; AVX2=1. QtGui binary hash changed check passed. No tolerance change, case removal, test binary rebuild between A/B, or feature disabling. The oracle reports 16777216 channels, 4147330 combined-vs-split differences, zero patched-vector-vs-split differences. This confirms the narrow patch resolves the reproduced raster defect on the tested Linux build; Windows is not yet verified.

Source-only 1920x1080 microbenchmark (ms/frame, 60 draws each):
- Baseline: 0.528257, 0.503294, 0.503415.
- Patched: 0.621347, 0.612494, 0.605818.
- Medians: 0.503415 -> 0.612494, approximately +21.7% time in this isolated Source/RGBA64 operation. This is a real measured concern, not an Export throughput measurement. SourceOver production path and full Export must be benchmarked before promotion.

Evidence artifact Ubuntu source A/B 17312961625, SHA256 387a6fbd277263a1f8c9d628c7af4fdfccd86987c390236c10466c79629426a4. Raw logs and binary hashes are retained by the original run.

## Ordinary validation remains blocked

Run 50495247890: Ubuntu integrated PASS; Windows full Release build and real worker integration PASS, project regressions 42/43 with original 4K case 10 fallback-pixel-mismatch at x=3839,y=132. Stock Qt is still in use in ordinary CI. Run 50495247877: normal/environment-only Bokeh diagnostics FAIL on both platforms. These results must remain visible. A green Linux source A/B is not production acceptance.

## B6a scope

Windows source build had explicitly disabled OpenGL with -DFEATURE_opengl=OFF but qwindowswindow.cpp still compiles isSoftwareGl() with QT_CONFIG(dynamicgl), referencing QOpenGLStaticContext and QOpenGLContext. MSVC errors C2653/C2065/C2027/C3861. This is a diagnostic Qt build configuration error, not evidence of candidate patch failure. Retry with Windows OpenGL enabled, preserving the pinned source SHA, exact patch, same test binaries, normal AVX2 and three-process A/B. Keep Linux evidence from B6 instead of needlessly rebuilding it. New dedicated Windows retry workflow does not replace the original stock SDK experiments; install failures for newer Windows SDKs remain unqualified.

No production code, defaults, accepted runtime, original test or ordinary CI gate modified. Custom QtBase diagnostic build is not a deployable application SDK. Do not promote until Windows A/B, deployment/dependency review, real Export performance comparison and full integrated runtime validation pass. No user runtime tests requested yet.
