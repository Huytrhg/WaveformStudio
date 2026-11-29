#include "projectcontroller.h"
#include "mainwindow.h"
#include "timelinewidget.h"
#include "timelineplayback.h"
#include "timelineaudio.h"
#include "spectrumanalyzer.h"
#include <QAction>
#include <QAbstractItemModel>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonDocument>
#include <QKeySequence>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QStatusBar>
#include <QUrl>
#include <QDebug>

namespace {
QString qtext(const std::string &s) { return QString::fromUtf8(s.data(), int(s.size())); }
std::string text(const QString &s) { return s.toUtf8().toStdString(); }
QString menuText(QString s) { return s.remove('&'); }
}
ProjectController::ProjectController(MainWindow *window) : QObject(window), window_(window)
{
    setObjectName(QStringLiteral("projectController"));
    media_ = window_->findChild<QListWidget *>(QStringLiteral("projectMediaList"));
    QMenu *file = nullptr; QPushButton *saveButton = nullptr;
    for (QAction *a : window_->menuBar()->actions())
        if (a->menu() && menuText(a->text()) == QStringLiteral("File")) file = a->menu();
    for (QPushButton *b : window_->findChildren<QPushButton *>())
        if (b->text() == QStringLiteral("Save Project")) { if (saveButton) return; saveButton = b; }
    if (file) for (QAction *a : file->actions())
        if (menuText(a->text()) == QStringLiteral("New Project")) originalNew_ = a;
    if (!file || !originalNew_ || !saveButton || !media_ || !window_->timelineWidget) {
        qWarning() << "Project Save/Load integration unavailable: expected UI controls not found."; return;
    }
    // Replace only the known metadata slot; preserve all video, audio and rendering connections.
    if (!QObject::disconnect(window_->player, &QMediaPlayer::durationChanged,
                             window_, &MainWindow::updateDuration)) {
        qWarning() << "Project Save/Load integration stopped: duration connection changed."; return;
    }
    connect(window_->player, &QMediaPlayer::durationChanged, this, [this](qint64 duration) {
        if (applying_ || (window_->timelinePlayback && window_->timelinePlayback->active())) return;
        if (restoredPreview_ && window_->pendingTimelineVideoPath.isEmpty()) {
            // Loading a project must not re-import its preview source or change saved clip metadata.
            // Match all qBound argument types to avoid ambiguous mixed-type overloads.
            const qint64 sliderDuration = qBound<qint64>(qint64(0), duration, qint64(2147483647));
            window_->positionSlider->setRange(0, static_cast<int>(sliderDuration));
            window_->positionSlider->setEnabled(duration > 0);
            window_->updateTimeLabel(window_->player->position(), duration);
            restorePreviewPosition();
        } else {
            restoredPreview_ = false;
            window_->updateDuration(duration); // Original Import Video behavior.
            queueDirtyCheck();
        }
    });
    connect(window_->player, &QMediaPlayer::sourceChanged, this, [this](const QUrl &source) {
        if (applying_ || (window_->timelinePlayback && window_->timelinePlayback->active())) return;
        ++generation_; restoreTimeout_.stop(); positionPending_ = restoredPreview_ = false;
        previewReference_ = source.toLocalFile(); savedPreviewPosition_ = 0;
    });
    connect(window_->player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::LoadedMedia || status == QMediaPlayer::BufferedMedia) restorePreviewPosition();
        else if (status == QMediaPlayer::InvalidMedia) { positionPending_ = false; restoreTimeout_.stop(); }
    });
    connect(window_->player, &QMediaPlayer::seekableChanged, this, [this](bool) { restorePreviewPosition(); });
    restoreTimeout_.setSingleShot(true); restoreTimeout_.setInterval(15000);
    connect(&restoreTimeout_, &QTimer::timeout, this, [this] {
        if (positionPending_) window_->statusBar()->showMessage("Project loaded; Preview seek was not available.", 8000);
        positionPending_ = false;
    });

    if(window_->timelinePlayback)connect(window_->timelinePlayback,&TimelinePlayback::modeChanged,this,[this](bool active){
        if(applying_)return;
        ++generation_;restoreTimeout_.stop();positionPending_=false;
        restoredPreview_=!active;
        previewReference_=window_->player->source().toLocalFile();
        savedPreviewPosition_=window_->player->position();
    });

    // Keep the original reset action alive for its existing Preview/analyzer cleanup.
    auto *newAction = new QAction(tr("New Project"), this);
    newAction->setObjectName("newProjectAction"); newAction->setShortcut(QKeySequence::New);
    file->insertAction(originalNew_, newAction); file->removeAction(originalNew_);
    auto *open = new QAction(tr("Open Project..."), this);
    open->setObjectName("openProjectAction"); open->setShortcut(QKeySequence::Open);
    auto *save = new QAction(tr("Save Project"), this);
    save->setObjectName("saveProjectAction"); save->setShortcut(QKeySequence::Save);
    auto *saveAs = new QAction(tr("Save Project As..."), this);
    saveAs->setObjectName("saveProjectAsAction"); saveAs->setShortcut(QKeySequence::SaveAs);
    QAction *before = file->actions().size() > 1 ? file->actions().at(1) : nullptr;
    file->insertAction(before, open); file->insertAction(before, save); file->insertAction(before, saveAs);
    file->insertSeparator(before);
    // Remove just the placeholder Save Project handler, not unrelated control connections.
    QObject::disconnect(saveButton, nullptr, window_, nullptr);
    saveButton->setToolTip(tr("Save Media, Timeline and Effects to .wfsproject."));
    connect(saveButton, &QPushButton::clicked, this, [this] { saveProject(); });
    connect(save, &QAction::triggered, this, [this] { saveProject(); });
    connect(saveAs, &QAction::triggered, this, [this] { saveProject(true); });
    connect(open, &QAction::triggered, this, [this] { openProject(); });
    connect(newAction, &QAction::triggered, this, [this] { newProject(); });
    connect(window_->timelineWidget, &TimelineWidget::historyChanged, this, [this] { queueDirtyCheck(); });
    connect(media_->model(), &QAbstractItemModel::rowsInserted, this, [this] { queueDirtyCheck(); });
    connect(media_->model(), &QAbstractItemModel::rowsRemoved, this, [this] { queueDirtyCheck(); });
    connect(media_->model(), &QAbstractItemModel::modelReset, this, [this] { queueDirtyCheck(); });
    connect(media_->model(), &QAbstractItemModel::dataChanged, this, [this] { queueDirtyCheck(); });
    connect(window_, &MainWindow::effectPropertiesChanged, this, [this] { queueDirtyCheck(); });
    savedFingerprint_ = WfsProject::contentFingerprint(snapshot());
    window_->installEventFilter(this); updateTitle();
}

WfsProject::Document ProjectController::snapshot() const
{
    WfsProject::Document doc;
    doc.timeline = window_->timelineWidget->projectTimeline();
    if (window_->timelineScrollArea) {
        doc.timeline.scrollX = window_->timelineScrollArea->horizontalScrollBar()->value();
        doc.timeline.scrollY = window_->timelineScrollArea->verticalScrollBar()->value();
    }
    if (media_) for (int i = 0; i < media_->count(); ++i) {
        const auto *item = media_->item(i);
        if (!item->data(Qt::UserRole).isValid()) continue;
        WfsProject::Media m; m.path = text(item->data(Qt::UserRole).toString()); m.name = text(item->text());
        m.duration = item->data(Qt::UserRole+1).toLongLong();
        const QString kind = item->data(Qt::UserRole+2).toString();
        m.kind = text(kind.isEmpty() ? QStringLiteral("Video") : kind);
        if(item->data(Qt::UserRole+3).isValid())m.hasAudio=item->data(Qt::UserRole+3).toBool()?1:0;
        doc.media.push_back(std::move(m));
    }
    const QString source = window_->player->source().toLocalFile();
    doc.previewPath = text(source.isEmpty() ? previewReference_ : source);
    doc.previewPosition = (source.isEmpty() || positionPending_) ? savedPreviewPosition_ : window_->player->position();
    if(window_->timelinePlayback && window_->timelinePlayback->active()){
        doc.previewPath=text(source);
        doc.previewPosition=source.isEmpty()?qint64(0):window_->timelinePlayback->sourcePosition();
    }
    if (window_->captureEffectProperties)
        doc.effectsJson=QJsonDocument(window_->captureEffectProperties()).toJson(QJsonDocument::Compact).toStdString();
    return doc;
}
void ProjectController::queueDirtyCheck()
{
    if (applying_ || dirtyQueued_) return;
    dirtyQueued_ = true;
    QTimer::singleShot(0, this, [this] { dirtyQueued_ = false; if (!applying_) updateTitle(); });
}
void ProjectController::updateTitle()
{
    const QString name = projectPath_.isEmpty() ? tr("Untitled Timeline") : QFileInfo(projectPath_).fileName();
    window_->setWindowTitle(QStringLiteral("WaveformStudio - %1[*]").arg(name));
    window_->setWindowModified(WfsProject::contentFingerprint(snapshot()) != savedFingerprint_);
}
void ProjectController::report(const QString &title, const QString &message)
{
    QMessageBox box(QMessageBox::Warning, title, message, QMessageBox::Ok, window_);
    box.setTextFormat(Qt::PlainText); box.exec();
}
bool ProjectController::canReplaceProject()
{
    if (applying_ || prompting_) return false;
    if(window_->timelineExportRunning){report(tr("Export in progress"),tr("Finish or cancel Timeline Export first."));return false;}
    if(!window_->pendingTimelineVideoPath.isEmpty()){
        report(tr("Video import in progress"),tr("Finish inspecting the video before changing projects."));return false;
    }
    if(window_->timelineAudio && window_->timelineAudio->importPending()){
        report(tr("Audio import in progress"),tr("Finish the import or click Import Audio again to cancel it."));return false;
    }
    if (window_->timelineWidget->hasActiveGesture()) {
        report(tr("Timeline busy"), tr("Finish dragging the Playhead or clip before changing projects.")); return false;
    }
    for (QProcess *process : window_->findChildren<QProcess *>(QString(), Qt::FindDirectChildrenOnly))
        if (process->state() != QProcess::NotRunning) {
            report(tr("Export in progress"), tr("Finish or cancel the export before changing or closing projects.")); return false;
        }
    return true;
}
bool ProjectController::maybeSave()
{
    updateTitle();
    if (!window_->isWindowModified()) return true;
    QScopedValueRollback<bool> guard(prompting_, true);
    QMessageBox box(QMessageBox::Question, tr("Unsaved project"),
        tr("Save Media, Timeline and Effect changes before continuing?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, window_);
    box.setDefaultButton(QMessageBox::Save);
    const int choice = box.exec();
    if (choice == QMessageBox::Save) return saveProject();
    return choice == QMessageBox::Discard;
}
bool ProjectController::saveProject(bool saveAs)
{
    if (applying_ || window_->timelineWidget->hasActiveGesture()) return false;
    if(window_->timelineAudio && window_->timelineAudio->importPending()){
        report(tr("Audio import in progress"),tr("Finish or cancel the audio import before saving."));return false;
    }
    if(!window_->pendingTimelineVideoPath.isEmpty()){
        report(tr("Media still loading"),tr("Finish inspecting the video before saving."));return false;
    }
    QString path = projectPath_;
    if (saveAs || path.isEmpty()) {
        path = QFileDialog::getSaveFileName(window_, tr("Save WaveformStudio Project"),
            path.isEmpty() ? QStringLiteral("Untitled.wfsproject") : path, tr("WaveformStudio Project (*.wfsproject)"));
        if (path.isEmpty()) return false;
        if (!path.endsWith(QStringLiteral(".wfsproject"), Qt::CaseInsensitive)) {
            path += QStringLiteral(".wfsproject");
            if (QFileInfo::exists(path) && QMessageBox::question(window_, tr("Replace Project"),
                    tr("The resulting .wfsproject file already exists. Replace it?"),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return false;
        }
    }
    const auto doc = snapshot(); QString error;
    if (!WfsProject::write(path, doc, &error)) { report(tr("Project not saved"), error); return false; }
    projectPath_ = QFileInfo(path).absoluteFilePath();
    savedFingerprint_ = WfsProject::contentFingerprint(doc); updateTitle();
    window_->statusBar()->showMessage(tr("Saved Media, Timeline and Effects: %1").arg(projectPath_), 6000);
    return true;
}
void ProjectController::openProject()
{
    if (!canReplaceProject()) return;
    const QString path = QFileDialog::getOpenFileName(window_, tr("Open WaveformStudio Project"), projectPath_,
                                                     tr("WaveformStudio Project (*.wfsproject)"));
    if (path.isEmpty()) return;
    WfsProject::Document doc; QString error;
    if (!WfsProject::read(path, &doc, &error)) { report(tr("Project not opened"), error); return; }
    if (!maybeSave()) return;
    // Save in maybeSave can overwrite this same path. Re-read rather than load a stale snapshot.
    if (!WfsProject::read(path, &doc, &error)) { report(tr("Project not opened"), error); return; }
    // Resolve paths on the temporary document, before touching the active project.
    const QStringList missing = WfsProject::missingSources(doc);
    QString browseDirectory = QFileInfo(path).absolutePath();
    int relinked = 0;
    for (const QString &oldPath : missing) {
        if (QFileInfo(oldPath).isFile()) continue; // Source may have reappeared.
        bool resolved = false;
        bool skipRemaining = false;
        while (!resolved) {
            QMessageBox box(QMessageBox::Warning, tr("Missing source media"),
                tr("Source not found:\n%1\n\n"
                   "Locate the same original media file at its new location. "
                   "Clip timing and source duration will be preserved; the file's content "
                   "and duration are not verified.").arg(oldPath),
                QMessageBox::Cancel, window_);
            box.setTextFormat(Qt::PlainText);
            auto *locate = box.addButton(tr("Locate..."), QMessageBox::ActionRole);
            auto *skip = box.addButton(tr("Skip this source"), QMessageBox::ActionRole);
            auto *offline = box.addButton(tr("Open remaining offline"), QMessageBox::AcceptRole);
            box.setDefaultButton(QMessageBox::Cancel);
            box.setEscapeButton(QMessageBox::Cancel);
            box.exec();
            if (box.clickedButton() == skip) break;
            if (box.clickedButton() == offline) { skipRemaining = true; break; }
            if (box.clickedButton() != locate) return; // Cancel the entire Open.
            const QString replacement = QFileDialog::getOpenFileName(window_,
                tr("Locate original media"), browseDirectory,
                tr("Media files (*.mp4 *.m4v *.mov *.mkv *.avi *.wmv *.webm *.mp3 *.wav *.flac *.aac *.m4a *.ogg);;All files (*.*)"));
            if (replacement.isEmpty()) continue; // Back to the missing-source choices.
            browseDirectory = QFileInfo(replacement).absolutePath();
            if (!WfsProject::relinkMissingSource(doc, oldPath, replacement, &error)) {
                report(tr("Source not relinked"), error);
                continue;
            }
            ++relinked;
            resolved = true;
        }
        if (skipRemaining) break;
    }
    const QString projectFile = QFileInfo(path).absoluteFilePath();
    applyDocument(doc, projectFile);
    if (relinked > 0) {
        // Even Preview-only relinks must be saved. Navigation fingerprints exclude Preview.
        savedFingerprint_.clear();
        updateTitle();
        window_->statusBar()->showMessage(
            tr("Relinked %1 source(s). Save Project to keep the new paths.").arg(relinked), 10000);
    }
}
void ProjectController::newProject()
{
    if (canReplaceProject() && maybeSave()) applyDocument(WfsProject::emptyDocument(), QString());
}
void ProjectController::applyDocument(const WfsProject::Document &doc, const QString &path)
{
    QScopedValueRollback<bool> guard(applying_, true);
    ++generation_; restoreTimeout_.stop(); positionPending_ = false;
    if(window_->timelinePlayback)window_->timelinePlayback->leave(false);
    window_->cancelVideoProbe(); window_->spectrumTimer->stop();
    originalNew_->trigger(); // The exact, existing renderer/analyzer reset code remains unchanged.
    window_->isSeeking = false;
    QString error;
    // decode() has already validated this state and no event loop runs before this commit.
    if (!window_->timelineWidget->restoreProjectTimeline(doc.timeline, &error)) {
        report(tr("Project not restored"), error); return;
    }
    media_->clear();
    for (const auto &m : doc.media) {
        auto *item = new QListWidgetItem(qtext(m.name), media_);
        item->setData(Qt::UserRole, qtext(m.path)); item->setData(Qt::UserRole+1, qlonglong(m.duration));
        item->setData(Qt::UserRole+2, qtext(m.kind)); item->setToolTip(qtext(m.path));
        if(m.hasAudio>=0)item->setData(Qt::UserRole+3,m.hasAudio!=0);
    }
    if (media_->count() == 0) {
        auto *placeholder = new QListWidgetItem("No media imported yet", media_); placeholder->setFlags(Qt::NoItemFlags);
    } else media_->setCurrentRow(0);
    // A v1 project has no effect state: reset to startup defaults rather than
    // inheriting another project's effect settings. v2 was validated before Open.
    if (window_->restoreEffectProperties)
        window_->restoreEffectProperties(QJsonDocument::fromJson(QByteArray::fromStdString(doc.effectsJson)).object());
    previewReference_ = qtext(doc.previewPath); savedPreviewPosition_ = doc.previewPosition;
    restoredPreview_ = true;
    if (!previewReference_.isEmpty() && QFileInfo(previewReference_).isFile()) {
        positionPending_ = true;
        window_->videoInfoLabel->setText(QFileInfo(previewReference_).fileName());
        window_->player->setSource(QUrl::fromLocalFile(previewReference_));
        window_->spectrumAnalyzer->analyzeFile(previewReference_);
        restoreTimeout_.start();
    } else if (!previewReference_.isEmpty()) {
        window_->videoInfoLabel->setText(tr("Missing: %1").arg(QFileInfo(previewReference_).fileName()));
    }
    projectPath_ = path;
    savedFingerprint_ = WfsProject::contentFingerprint(snapshot()); updateTitle();
    const quint64 generation = generation_; const int x = doc.timeline.scrollX, y = doc.timeline.scrollY;
    QTimer::singleShot(0, this, [this, generation, x, y] {
        if (generation != generation_) return;
        if (window_->timelineScrollArea) {
            window_->timelineScrollArea->horizontalScrollBar()->setValue(x);
            window_->timelineScrollArea->verticalScrollBar()->setValue(y);
        }
        restorePreviewPosition();
    });
    window_->statusBar()->showMessage(path.isEmpty() ? tr("New project") :
        tr("Project opened; Effect Properties restored."), 7000);
}
void ProjectController::restorePreviewPosition()
{
    if (applying_ || (window_->timelinePlayback && window_->timelinePlayback->active()) ||
        !positionPending_ || window_->player->source().toLocalFile() != previewReference_) return;
    if (window_->player->duration() <= 0 || (!window_->player->isSeekable() && savedPreviewPosition_ > 0)) return;
    window_->positionSlider->setRange(0, int(qMin<qint64>(window_->player->duration(), 2147483647)));
    window_->positionSlider->setEnabled(true);
    const qint64 target = qMin(savedPreviewPosition_, window_->player->duration());
    positionPending_ = false; restoreTimeout_.stop();
    window_->player->setPosition(target); // Do not auto-play an opened project.
    window_->player->pause();
    window_->updatePosition(target);
}
bool ProjectController::eventFilter(QObject *object, QEvent *event)
{
    if (object == window_ && event->type() == QEvent::Close) {
        if (!canReplaceProject() || !maybeSave()) {
            static_cast<QCloseEvent *>(event)->ignore(); return true;
        }
    }
    return QObject::eventFilter(object, event);
}
