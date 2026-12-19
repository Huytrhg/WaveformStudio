// ISOLATED DIAGNOSTIC ONLY. Never include or link this into WaveformStudio.
// Qt 6.8.3's environment feature override is ineffective (QTBUG-150796).
// QtGui selects raster functions in a library constructor, not first paint.
// Therefore this executable links ONLY Core and loads the Gui payload later.
#include <QtCore/private/qsimd_p.h>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QLibrary>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <iostream>
#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#if QT_VERSION != QT_VERSION_CHECK(6, 8, 3) || !defined(Q_PROCESSOR_X86_64)
#error "This private-API diagnostic is restricted to Qt 6.8.3 x86-64"
#endif
QT_USE_NAMESPACE

static bool guiAlreadyLoaded() {
#ifdef Q_OS_WIN
    return GetModuleHandleW(L"Qt6Gui.dll") != nullptr || GetModuleHandleW(L"Qt6Guid.dll") != nullptr;
#else
    void *handle = dlopen("libQt6Gui.so.6", RTLD_NOLOAD | RTLD_NOW);
    if (!handle) return false;
    dlclose(handle);
    return true;
#endif
}
int main(int argc, char **argv) {
    if (guiAlreadyLoaded()) {
        std::cerr << "WFS-B5 control setup failed: QtGui raster dispatch already initialized\n";
        return 2;
    }
    const char *request = std::getenv("WFS_BOKEH_DIAG_MASK_AVX2");
    const bool control = request && std::strcmp(request, "1") == 0;
    const auto before = qCpuFeatures();
    if (control) {
        if (!(before & CpuFeatureAVX2) || (qCompilerCpuFeatures & CpuFeatureAVX2)) {
            std::cerr << "WFS-B5 unavailable AVX2 control: absent or compiler-required feature\n";
            return 2;
        }
        std::atomic_fetch_and_explicit(QT_MANGLE_NAMESPACE(qt_cpu_features),
            QCpuFeatureType(~QCpuFeatureType(CpuFeatureAVX2)), std::memory_order_relaxed);
    }
    const auto after = qCpuFeatures();
    std::cout << "WFS-B5 dispatch guiLoadedBefore=0 control=" << control << " before=0x" << std::hex
              << before << " after=0x" << after << std::dec
              << " avx2Before=" << bool(before & CpuFeatureAVX2)
              << " avx2After=" << bool(after & CpuFeatureAVX2)
              << " qCpuHasFeatureAVX2=" << bool(qCpuHasFeature(AVX2)) << std::endl;
    if (control && ((after & CpuFeatureAVX2) || qCpuHasFeature(AVX2) ||
                    ((before ^ after) != CpuFeatureAVX2))) {
        std::cerr << "WFS-B5 control setup failed: actual feature mask not isolated\n";
        return 2;
    }
    const auto directory = QFileInfo(QString::fromLocal8Bit(argv[0])).absoluteDir();
    QLibrary payload(directory.filePath(QStringLiteral("bokeh_diagnostics_payload")));
    // QtGui may own thread-local state. Keep the diagnostic library loaded
    // for the process lifetime rather than unloading it after the last draw.
    payload.setLoadHints(QLibrary::ResolveAllSymbolsHint | QLibrary::PreventUnloadHint);
    if (!payload.load()) {
        std::cerr << "WFS-B5 payload load failed: " << payload.errorString().toStdString() << '\n';
        return 2;
    }
    using Entry = int (*)(int, char **);
    const auto run = reinterpret_cast<Entry>(payload.resolve("wfsRunBokehDiagnostic"));
    if (!run || !guiAlreadyLoaded() || qCpuFeatures() != after) {
        std::cerr << "WFS-B5 payload/dispatch setup failed\n";
        return 2;
    }
    std::cout << "WFS-B5 QtGui loaded after mask verification" << std::endl;
    const int result = run(argc, argv);
    if (qCpuFeatures() != after) {
        std::cerr << "WFS-B5 control invalidated: feature mask changed during rendering\n";
        return 2;
    }
    return result;
}
