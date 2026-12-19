#pragma once
// Read-only verification. No feature mask changes, no production dependency.
#include <QtCore/private/qsimd_p.h>
#include <QtCore/QByteArray>
#include <iostream>
QT_USE_NAMESPACE
inline bool normalAvx2() {
#if defined(Q_PROCESSOR_X86_64)
    const bool enabled = qCpuHasFeature(AVX2);
    std::cout << "WFS-B6 dispatch Qt=" << qVersion() << " mask=0x"
              << std::hex << qCpuFeatures() << std::dec << " avx2=" << enabled << std::endl;
    return enabled && qgetenv("QT_NO_CPU_FEATURE").isEmpty()
        && qgetenv("WFS_BOKEH_DIAG_MASK_AVX2").isEmpty();
#else
    return false;
#endif
}
