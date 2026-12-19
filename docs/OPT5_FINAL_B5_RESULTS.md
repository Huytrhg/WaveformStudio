# OPT-5 Final-B5a - verified dual-platform raster-dispatch evidence

## State

Diagnosis advanced; NOT a production fix or Final acceptance. Tested source: ead4a7b7332768431993e03ffacf27843e30a373, diagnostic run50493971886. This result document is a documentation-only addition after that tested source. Application code, original exact comparator/preflight, original project tests and production defaults have not changed in B3-B5a.

Both Qt6.8.3 Release diagnostic builds passed. The normal-dispatch and environment-only runs failed exact assertions on both platforms. The verified process-local control passed all original preflight rows and every repeated-raster comparison on both platforms. Normal failures remain red; a passing diagnostic control does not pardon them.

| Process | Windows exact comparison failures | Ubuntu exact comparison failures | Effective AVX2 |
|---|---:|---:|---|
| Normal CPU dispatch | 23 | 10 | on |
| QT_NO_CPU_FEATURE=avx2 only | 13 | 10 | STILL on |
| Verified AVX2 bit cleared before loading QtGui | 0 | 0 | off |

These are failed comparisons counted by the standalone diagnostic, not numbers of CTest test executables. The Windows environment-run count differs because the observed raster repeatability defect is nondeterministic. All additional failing raster comparisons are RGBA8888 + CompositionMode_Source. The tested SourceOver cases and Source on ARGB32_Premultiplied are exact.

## Exact positive-control evidence

Each OS: original verify at320x180,1280x720,1920x1080,3840x2160 reports status=pass, exact=12/12, guarded=9/9, prepared=5/5, fallback=3/3, fallback exact replay=3/3. All88 additional raster comparisons pass across two sizes, two image formats and two composition modes. These include Reference/Reference, candidate/candidate, Reference/candidate, Reference/frozen and frozen/frozen comparisons. No tolerance, transparent-RGB exemption, image-format replacement, excluded test or weakened assertion was used.

Windows job155802568110:
```
normal: guiLoadedBefore=0 control=0 before=0x800000007affffff after=0x800000007affffff avx2Before=1 avx2After=1 qCpuHasFeatureAVX2=1
normal: exact failures=23
environment only: avx2After=1 qCpuHasFeatureAVX2=1; exact failures=13
verified: guiLoadedBefore=0 control=1 before=0x800000007affffff after=0x800000007affdfff avx2Before=1 avx2After=0 qCpuHasFeatureAVX2=0
verified: QtGui loaded after mask verification
verified: exact failures=0
```
Ubuntu job155802568365:
```
normal: guiLoadedBefore=0 control=0 before=0x800000027bffffff after=0x800000027bffffff avx2Before=1 avx2After=1 qCpuHasFeatureAVX2=1
normal: exact failures=10
environment only: avx2After=1 qCpuHasFeatureAVX2=1; exact failures=10
verified: guiLoadedBefore=0 control=1 before=0x800000027bffffff after=0x800000027bffdfff avx2Before=1 avx2After=0 qCpuHasFeatureAVX2=0
verified: QtGui loaded after mask verification
verified: exact failures=0
```

Artifacts from run50493971886 (normal-dispatch.txt, env-control.txt, verified-control.txt):
- Windows17311808246, ZIP SHA256 4e7e8d611274db1a0451647ed920808f34719b7469940f3a787c7f691bf6113b.
- Ubuntu17311694498, ZIP SHA256 7b5f8e5e5eba5dbcc3b3a992aa2778c757b168cc56aa7b33947f250620456eaa.

## Interpretation and limits

The experiment isolates a causal dependency on Qt's AVX2-selected raster paths for these fixtures; the failure reproduces even from a frozen particle list with the same restored destination allocation and unchanged sprite. It is not necessary to execute prepared motion/culling to trigger it. B4's environment-only attempt was not an AVX2-disable control: Qt's parser bug QTBUG-150796 leaves the bit set, now also directly observed on both runners. B5 at c84ca686 was also insufficient because linked QtGui initializes raster dispatch before main; only B5a's Core-only launcher and delayed Gui load is the valid intervention.

Source inspection identifies a specific plausible mechanism: Qt6.8.3 comp_func_Source_rgb64_avx2 uses separately rounded products in its scalar/alignment edges and combined rounding in its vector body, with intermediate raster buffers not necessarily32-byte aligned. This fits the Source/RGBA8888 sensitivity, but an instruction-level trace or targeted Qt patch A/B is still needed before attributing every differing pixel to that exact helper. Do not overstate this as a fully proven upstream patch.

Disabling AVX2 is an isolated diagnostic intervention ONLY. It is not linked into WaveformStudio, the ordinary regression binary or actual worker integration, and is not a chosen production workaround. The appropriate remaining engineering task is a narrow backend/dependency remedy validated with normal CPU dispatch, not a global performance-feature disable, tolerance change or skipped Source case.

## Separate integration evidence and remaining gate

Unchanged application/parity sources passed both full Release builds, complete project regressions and actual worker integration in B3 run50492745353 and B4 run50493196372. Independent diagnostics still failed. Therefore even two green integrated runs do not prove the backend defect fixed. Integrated run50493971907 for the tested B5a source was still running when this document was prepared; it is not counted as passed here.

Final remains open. Preserve accepted user runtime291ce79 and production defaults. No application overlay/ZIP or repeated user long-playback/QSV benchmark requested at this diagnosis checkpoint. Normal-dispatch byte-exact preflight and full regression/integration evidence are required for a future fix; hosted CPU/offscreen checks do not replace QSV/GUI/audio-device acceptance.
