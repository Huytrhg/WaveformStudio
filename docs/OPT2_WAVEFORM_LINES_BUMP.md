# OPT-2 follow-up — Waveform Lines Bump

Date: 2026-12-02
Baseline: d1e8163577b8be8acd895c2cd413196ba757cfe3
Status: user authorized Lines algorithm follow-up; integration validation pending.

Authoritative reference: repository-root Waveform Lines Doc.md, blob bdb0ca97fd6137918d55ec37f75ece69cbf10de0. Read the actual file, not earlier inferred pulse design. The current Lines renderer uses a compact cosine pulse weighted by upper 40% FFT bands; the specification instead defines one/two seeded Gaussian bumps, asymmetric envelope and two independently colored mirrored time-shifted contours. Formula and numeric examples agree. Preserve accepted non-Lines paths. Distinguish mathematical implementation from application-specific clock/FFT/paint/property adaptation and disclose any deviations. Do not declare new Lines visual acceptance without Windows review.
