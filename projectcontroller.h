#ifndef WFSPROJECTCONTROLLER_H
#define WFSPROJECTCONTROLLER_H
#include "projectdocument.h"
#include <QObject>
#include <QPointer>
#include <QTimer>

class MainWindow;
class QAction;
class QListWidget;

// Thin application adapter. Rendering, effects and export remain in MainWindow.
class ProjectController final : public QObject
{
public:
    explicit ProjectController(MainWindow *window);
protected:
    bool eventFilter(QObject *object, QEvent *event) override;
private:
    WfsProject::Document snapshot() const;
    void queueDirtyCheck();
    void updateTitle();
    bool canReplaceProject();
    bool maybeSave();
    bool saveProject(bool saveAs = false);
    void openProject();
    void newProject();
    void applyDocument(const WfsProject::Document &doc, const QString &path);
    void restorePreviewPosition();
    void report(const QString &title, const QString &message);
    MainWindow *window_;
    QPointer<QAction> originalNew_;
    QPointer<QListWidget> media_;
    QString projectPath_, previewReference_;
    QByteArray savedFingerprint_;
    qint64 savedPreviewPosition_ = 0;
    quint64 generation_ = 0;
    bool applying_ = false, prompting_ = false, dirtyQueued_ = false;
    bool restoredPreview_ = false, positionPending_ = false;
    QTimer restoreTimeout_;
};
#endif
