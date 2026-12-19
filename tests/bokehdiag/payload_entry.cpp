// Diagnostic library entry only. QtGui is loaded by the Core-only launcher
// after its CPU-mask intervention, so raster dispatch initializes afterward.
#include <QtCore/qglobal.h>
int wfsBokehDiagnosticMain(int argc, char **argv);
extern "C" Q_DECL_EXPORT int wfsRunBokehDiagnostic(int argc, char **argv) {
    return wfsBokehDiagnosticMain(argc, argv);
}
