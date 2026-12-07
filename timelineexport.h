#ifndef WFS_TIMELINE_EXPORT_H
#define WFS_TIMELINE_EXPORT_H
#include "projectrules.h"
#include <QStringList>
class QWidget;
namespace WfsTimelineExport {
// workerRunning is GUI-thread-only and true until the worker is joined;
// the caller retains its separate modal export-flow guard.
void runDialog(QWidget *parent,const WfsProject::Timeline &timeline,const QStringList &protectedPaths,
               bool &workerRunning);
}
#endif
