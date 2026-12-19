#include "dispatch_check.h"
int wfsBokehDiagnosticMain(int argc, char **argv);
int main(int argc, char **argv) {
    if (!normalAvx2()) return 2;
    return wfsBokehDiagnosticMain(argc, argv);
}
