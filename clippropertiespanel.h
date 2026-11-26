#ifndef CLIPPROPERTIESPANEL_H
#define CLIPPROPERTIESPANEL_H

#include "timelinewidget.h"
#include "timelinecliprules.h"
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QVBoxLayout>

// Header-only QWidget, no new moc/CMake target required. Effects properties stay intact.
class ClipPropertiesPanel final : public QWidget
{
public:
    explicit ClipPropertiesPanel(TimelineWidget *timeline, QWidget *parent = nullptr)
        : QWidget(parent), timeline_(timeline)
    {
        setObjectName(QStringLiteral("clipPropertiesPanel"));
        setMinimumWidth(265); setMaximumWidth(315);
        setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Preferred);
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(8,4,8,4); layout->setSpacing(4);
        auto *title = new QLabel(tr("CLIP PROPERTIES"),this);
        title->setObjectName(QStringLiteral("sectionTitle"));
        layout->addWidget(title);
        name_ = new QLineEdit(this); name_->setReadOnly(true);
        name_->setObjectName(QStringLiteral("clipName"));
        track_ = new QLabel(this); track_->setObjectName(QStringLiteral("clipTrack"));
        start_ = new QLineEdit(this); start_->setObjectName(QStringLiteral("clipStart"));
        length_ = new QLineEdit(this); length_->setObjectName(QStringLiteral("clipDuration"));
        end_ = new QLineEdit(this); end_->setObjectName(QStringLiteral("clipEnd")); end_->setReadOnly(true);
        for (QLineEdit *field : {start_,length_}) {
            field->setPlaceholderText(QStringLiteral("00:00:00.000"));
            field->setMaxLength(13);
            field->setToolTip(tr("HH:MM:SS.mmm. Edit both values, then press Apply or Enter."));
        }
        start_->setToolTip(tr("Project position. Moving Start preserves Source In and the media content."));
        length_->setToolTip(tr("Clip length. Changing Duration trims/restores the right edge, within the source length."));
        auto *form = new QFormLayout;
        form->setContentsMargins(0,0,0,0); form->setSpacing(3);
        form->addRow(tr("Clip"),name_);
        form->addRow(tr("Track"),track_);
        form->addRow(tr("Start"),start_);
        form->addRow(tr("Duration"),length_);
        form->addRow(tr("End"),end_);
        layout->addLayout(form);
        message_ = new QLabel(this); message_->setObjectName(QStringLiteral("clipPropertiesMessage"));
        message_->setWordWrap(true); message_->setMinimumHeight(30);
        message_->setStyleSheet(QStringLiteral("font-size:8pt;"));
        layout->addWidget(message_);
        auto *buttons = new QHBoxLayout;
        apply_ = new QPushButton(tr("Apply"),this); apply_->setObjectName(QStringLiteral("applyClipProperties"));
        revert_ = new QPushButton(tr("Revert"),this); revert_->setObjectName(QStringLiteral("revertClipProperties"));
        apply_->setAutoDefault(false); revert_->setAutoDefault(false);
        buttons->addWidget(apply_); buttons->addWidget(revert_);
        layout->addLayout(buttons); layout->addStretch(1);
        connect(start_,&QLineEdit::textChanged,this,[this] { validateDraft(); });
        connect(length_,&QLineEdit::textChanged,this,[this] { validateDraft(); });
        connect(start_,&QLineEdit::returnPressed,this,[this] { applyDraft(); });
        connect(length_,&QLineEdit::returnPressed,this,[this] { applyDraft(); });
        connect(apply_,&QPushButton::clicked,this,[this] { applyDraft(); });
        connect(revert_,&QPushButton::clicked,this,[this] { refresh(); });
        if (timeline_) {
            connect(timeline_,&TimelineWidget::selectedClipChanged,this,[this] { refresh(); });
            connect(timeline_,&TimelineWidget::editRejected,this,[this](const QString &error) { message_->setText(error); });
            connect(timeline_,&QObject::destroyed,this,[this] { timeline_ = nullptr; refresh(); });
        }
        refresh();
    }

private:
    static QString timecode(qint64 value)
    {
        return QString::fromStdString(TimelineClipRules::formatTimecode(value));
    }
    bool readDraft(qint64 &start, qint64 &length) const
    {
        TimelineClipRules::Time a = 0, b = 0;
        if (!TimelineClipRules::parseTimecode(start_->text().toStdString(),a) ||
            !TimelineClipRules::parseTimecode(length_->text().toStdString(),b)) return false;
        start = static_cast<qint64>(a); length = static_cast<qint64>(b);
        return true;
    }
    void refresh()
    {
        loaded_ = timeline_ ? timeline_->selectedClipProperties() : TimelineWidget::ClipProperties();
        const QSignalBlocker blockStart(start_), blockLength(length_);
        name_->setText(loaded_.valid ? loaded_.name : tr("No clip selected"));
        name_->setToolTip(loaded_.sourcePath);
        name_->setCursorPosition(0);
        track_->setText(loaded_.valid ? loaded_.trackName : QStringLiteral("-"));
        start_->setText(loaded_.valid ? timecode(loaded_.start) : QString());
        length_->setText(loaded_.valid ? timecode(loaded_.duration) : QString());
        end_->setText(loaded_.valid ? timecode(loaded_.end) : QString());
        start_->setEnabled(loaded_.valid && !loaded_.locked);
        length_->setEnabled(loaded_.valid && !loaded_.locked);
        apply_->setEnabled(false); revert_->setEnabled(false);
        if (!loaded_.valid) message_->setText(tr("Select a Timeline clip to inspect its timing."));
        else if (loaded_.locked) message_->setText(tr("Track locked. Unlock it before editing."));
        else if (loaded_.sourceDuration > 0)
            message_->setText(tr("Source In %1 / Length %2").arg(timecode(loaded_.sourceIn),timecode(loaded_.sourceDuration)));
        else message_->setText(tr("Source length unavailable; only Timeline bounds can be checked."));
    }
    void validateDraft()
    {
        apply_->setEnabled(false);
        if (!timeline_ || !loaded_.valid || loaded_.locked) return;
        const bool dirty = start_->text() != timecode(loaded_.start) || length_->text() != timecode(loaded_.duration);
        revert_->setEnabled(dirty);
        qint64 start = 0, length = 0;
        if (!readDraft(start,length)) {
            end_->clear(); message_->setText(tr("Use HH:MM:SS.mmm, up to 12:00:00.000.")); return;
        }
        end_->setText(timecode(start+length));
        QString error;
        if (!timeline_->validateSelectedClipTiming(start,length,&error)) {
            message_->setText(error); return;
        }
        const bool changed = start != loaded_.start || length != loaded_.duration;
        apply_->setEnabled(changed);
        message_->setText(changed ? tr("Pending changes. Apply commits one Undo step.") : tr("No timing changes."));
    }
    void applyDraft()
    {
        if (!timeline_ || !apply_->isEnabled()) return;
        // Never apply a stale draft to a different clip after a selection/history change.
        const auto current = timeline_->selectedClipProperties();
        if (!current.valid || current.id != loaded_.id) { refresh(); return; }
        qint64 start = 0, length = 0;
        if (!readDraft(start,length)) { validateDraft(); return; }
        QString error;
        if (!timeline_->setSelectedClipTiming(start,length,&error)) { message_->setText(error); return; }
        refresh();
    }
    QPointer<TimelineWidget> timeline_;
    TimelineWidget::ClipProperties loaded_;
    QLineEdit *name_ = nullptr, *start_ = nullptr, *length_ = nullptr, *end_ = nullptr;
    QLabel *track_ = nullptr, *message_ = nullptr;
    QPushButton *apply_ = nullptr, *revert_ = nullptr;
};
#endif
