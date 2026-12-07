#ifndef WFS_TIMELINE_EXPORT_H
#define WFS_TIMELINE_EXPORT_H
#include "projectrules.h"
#include <QStringList>
class QWidget;
namespace WfsTimelineExport {
void runDialog(QWidget *parent,const WfsProject::Timeline &timeline,const QStringList &protectedPaths,
               bool &workerRunning);
}
#endif
