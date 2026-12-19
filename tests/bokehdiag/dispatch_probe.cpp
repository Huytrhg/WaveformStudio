// ISOLATED DIAGNOSTIC ONLY. Never include or link this into WaveformStudio.
// Qt 6.8.3's QT_NO_CPU_FEATURE parser cannot match its leading-space names
// (upstream QTBUG-150796). Read back the actual feature mask instead of
// assuming the environment variable disabled anything.
#include <QtCore/private/qsimd_p.h>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <iostream>

#if QT_VERSION != QT_VERSION_CHECK(6, 8, 3) || !defined(Q_PROCESSOR_X86_64)
#error "This private-API diagnostic is restricted to Qt 6.8.3 x86-64"
#endif
QT_USE_NAMESPACE

int wfsBokehDiagnosticMain(int argc, char **argv);
int main(int argc, char **argv) {
    const char *request = std::getenv("WFS_BOKEH_DIAG_MASK_AVX2");
    const bool control = request && std::strcmp(request, "1") == 0;
    const auto before = qCpuFeatures();
    if (control) {
        if (!(before & CpuFeatureAVX2) || (qCompilerCpuFeatures & CpuFeatureAVX2)) {
            std::cerr << "WFS-B5 unavailable AVX2 control: absent or compiler-required feature\n";
            return 2;
        }
        // This single-threaded, diagnostic-process-only write precedes
        // QGuiApplication and every image/painter/worker construction.
        // Leave all other CPU features and the initialized bit untouched.
        std::atomic_fetch_and_explicit(QT_MANGLE_NAMESPACE(qt_cpu_features),
            QCpuFeatureType(~QCpuFeatureType(CpuFeatureAVX2)), std::memory_order_relaxed);
    }
    const auto after = qCpuFeatures();
    std::cout << "WFS-B5 dispatch control=" << control << " before=0x" << std::hex
              << before << " after=0x" << after << std::dec
              << " avx2Before=" << bool(before & CpuFeatureAVX2)
              << " avx2After=" << bool(after & CpuFeatureAVX2)
              << " qCpuHasFeatureAVX2=" << bool(qCpuHasFeature(AVX2)) << std::endl;
    if (control && ((after & CpuFeatureAVX2) || qCpuHasFeature(AVX2) ||
                    ((before ^ after) != CpuFeatureAVX2))) {
        std::cerr << "WFS-B5 control setup failed: actual feature mask not isolated\n";
        return 2;
    }
    const int result = wfsBokehDiagnosticMain(argc, argv);
    if (qCpuFeatures() != after) {
        std::cerr << "WFS-B5 control invalidated: feature mask changed during rendering\n";
        return 2;
    }
    return result;
}
