# OPT-5 Final-B6 - candidate raster fix and deterministic validation

Base 7f5e00cb871151afe90d26e02423206155de54bf. B5a verified normal-dispatch failure and the isolated AVX2-off positive control on both platforms. This checkpoint is not production acceptance.

## Source review and candidate

Public qtbase tags v6.8.3, v6.11.3 and v6.12.0 retain separate-rounding edge interpolation and combined-rounding AVX2 body in comp_func_Source_rgb64_avx2. The newer helper uses a different final packing instruction but still sums products before rounding. No verified upstream fix for this specific defect was identified in these inspected tags. The commercial 6.8 LTS series is not presumed available. Test public SDKs before choosing any dependency change.

Candidate patch targets only INTERPOLATE_PIXEL_RGB64_AVX2 in QtBase v6.8.3, commit c07c2d5a527a644d36e7853d55132ae38921682f. Use the existing AVX2 channel multiply/round helper on each weighted operand and add the two 16-bit results, matching the alignment-edge operation. No CPU feature is disabled. No project rendering source, default, original comparator or original preflight is changed.

Independent local GCC AVX2 arithmetic experiment: 16,777,216 sampled channels, 4,147,330 differences between combined and separate rounding, 0 candidate-vector differences against separate-rounding oracle. This is not proof of a Qt binary fix or an export performance result.

## Validation

- Public QPainter-only RGBA64 premultiplied Source reproducer: uniform inputs, varied row width, opacity and four aligned destination offsets, 10,240 cases per process. Check full raw equality across pixels/offsets and guard bytes, with non-noop rendering.
- Build original B3 diagnostic source unchanged as a second executable. Read Qt effective AVX2 in normal process and reject mask environments. Require all original exact rows and all additional comparisons to pass, three separate processes per SDK/candidate.
- Compare stock Qt 6.8.3, 6.11.3 and 6.12.0 on Windows and Ubuntu. Failures stay visible.
- Source A/B on each platform: build unmodified pinned QtBase, prove stable minimal failure, patch only the helper and rebuild same configuration, rerun same test binaries. Keep source SHA, patch, QtGui binary hashes, raw logs. Baseline expected-reproduction success is not production parity.
- Report informational Source microbenchmark; it is not actual Export performance. No application or dependency promotion until normal-dispatch A/B evidence, full integrated regressions, real Export baseline comparison, deployment/license review, and runtime acceptance. A custom QtBase-only diagnostic build must not be mixed with the stock application SDK.

All new files are diagnostic/experimental. B5 workflow and all ordinary CI gates are unchanged. If baseline fails to reproduce, a build fails, or patched tests fail, keep Final open. No user playback or QSV rerun yet.
