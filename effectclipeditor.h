#ifndef WFSEFFECTCLIPEDITOR_H
#define WFSEFFECTCLIPEDITOR_H
#include "effectprojectstate.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QScrollArea>
#include <QSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QMessageBox>
#include <QLabel>
#include <QRegularExpression>
#include <QListWidget>
#include <QDrag>
#include <QMimeData>
#include <QJsonDocument>
#include <QColorDialog>
#include <QPushButton>
#include <QColor>
#include <QIcon>
#include <QPixmap>
#include <QPainter>
#include <QStringList>

namespace WfsEffects {
// Keep ARGB storage separate from the visible label. Checkerboard makes
// translucent and transparent colors intelligible as well as opaque ones.
inline void setLineColorSwatch(QPushButton *button,const QString &label,const QString &value)
{
    const QColor color(value);
    button->setProperty("linesColor",value);
    button->setText(label);
    QPixmap swatch(96,20);
    swatch.fill(Qt::transparent);
    {
        QPainter p(&swatch);
        for(int y=0;y<20;y+=5)for(int x=0;x<96;x+=5)
            p.fillRect(x,y,5,5,((x/5+y/5)%2)?QColor("#b8bcc4"):QColor("#e6e8ec"));
        p.fillRect(swatch.rect(),color);
        p.setPen(QColor("#717781"));p.drawRect(swatch.rect().adjusted(0,0,-1,-1));
    }
    button->setIcon(QIcon(swatch));button->setIconSize(swatch.size());
    button->setToolTip(QObject::tr("Select %1 (%2)").arg(label,value));
}
inline QString typeForName(const QString &name)
{
    if(name=="Bokeh Overlay")return "Bokeh";
    if(name=="Rain Glass")return "RainGlass";
    if(name=="Glow")return "Glow";
    if(name=="Audio Zoom")return "AudioZoom";
    if(name=="Audio Shake")return "AudioShake";
    if(name=="Exposure Pulse")return "ExposurePulse";
    if(name=="Particles")return "Particles";
    if(name=="Audio Waveform" || name=="Spectrum Analyzer" || name=="Circular Waveform" ||
       name=="Audio Bars" || name=="Filled Waveform" || name=="Dancing Particles")return "Spectrum";
    return {};
}
inline QJsonObject makeClip(const QString &name,QJsonObject state)
{
    const auto type=typeForName(name);
    if(type.isEmpty())return {};
    if(type=="Spectrum"){
        const int mode=name=="Audio Waveform"?1:name=="Circular Waveform"?2:
            name=="Filled Waveform"?3:name=="Dancing Particles"?4:0;
        state.insert("VisualMode",mode);
        if(mode==1){
            // The new Lines preset follows the reference's layout; loading
            // an existing clip never rewrites its saved placement.
            state.insert("PositionX",50);state.insert("PositionY",85);state.insert("ScalePercent",70);
        }
    }else state.insert(enableKey(type),1);
    return {{"name",name},{"type",type},{"properties",state}};
}
class LibraryList : public QListWidget {
public:
    explicit LibraryList(QWidget *parent=nullptr):QListWidget(parent){
        setDragEnabled(true);setDragDropMode(QAbstractItemView::DragOnly);
        setDefaultDropAction(Qt::CopyAction);
    }
    std::function<QJsonObject(const QString&)> payload;
protected:
    void startDrag(Qt::DropActions) override {
        if(!currentItem() || !payload)return;
        const auto obj=payload(currentItem()->text());
        if(obj.isEmpty())return;
        auto *mime=new QMimeData;
        mime->setData("application/x-wfs-effect",QJsonDocument(obj).toJson(QJsonDocument::Compact));
        auto *drag=new QDrag(this);drag->setMimeData(mime);drag->exec(Qt::CopyAction);
    }
};
inline bool editClip(QWidget *parent,const QString &type,const QString &name,QJsonObject &state)
{
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Effect Properties: %1").arg(name));
    dialog.resize(480,560);
    auto *layout=new QVBoxLayout(&dialog);
    auto *hint=new QLabel(QObject::tr("These settings apply only to this effect clip. Changes are committed together."));
    hint->setWordWrap(true);layout->addWidget(hint);
    auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);
    auto *body=new QWidget;auto *form=new QFormLayout(body);scroll->setWidget(body);
    layout->addWidget(scroll,1);
    QJsonObject draft=withSpectrumSensitivityDefault(state);
    std::vector<std::function<bool()>> readers;
    for(const auto &spec:integerSpecs){
        const QString key=QString::fromLatin1(spec.key);
        if(groupForKey(key)!=type || key==enableKey(type))continue;
        QString label=key;
        label.replace(QRegularExpression("([a-z0-9])([A-Z])"),QStringLiteral("\\1 \\2"));
        if(key=="VisualMode" || key=="ColorMode" || key=="LinesColorMode" || key=="Interpolation" ||
            key=="BokehShape" || key=="BokehDirection"){
            auto *combo=new QComboBox;
            if(key=="VisualMode")combo->addItems({"Vertical Bars","Waveform Lines","Circular","Filled Waveform","Dancing Particles"});
            else if(key=="ColorMode")combo->addItems({"Gradient","Single Color"});
            else if(key=="LinesColorMode")combo->addItems({"Two Colors","Gradient"});
            else if(key=="Interpolation")combo->addItems({"Linear","Smooth","HSV"});
            else if(key=="BokehShape")combo->addItems({"Circle","Hexagon","Heart"});
            else combo->addItems({"0","1","2","3"});
            combo->setCurrentIndex(draft.value(key).toInt());form->addRow(label,combo);
            readers.push_back([&draft,key,combo]{draft.insert(key,combo->currentIndex());return true;});
        }else if(spec.minimum==0 && spec.maximum==1){
            auto *check=new QCheckBox;check->setChecked(draft.value(key).toInt()!=0);form->addRow(label,check);
            readers.push_back([&draft,key,check]{draft.insert(key,check->isChecked()?1:0);return true;});
        }else{
            auto *spin=new QSpinBox;spin->setRange(spec.minimum,spec.maximum);
            if(key=="SpectrumSensitivity")spin->setToolTip(QObject::tr(
                "Timeline Spectrum response speed (50 = original). Does not amplify FFT or change height."));
            spin->setValue(draft.value(key).toInt());form->addRow(label,spin);
            readers.push_back([&draft,key,spin]{draft.insert(key,spin->value());return true;});
        }
    }
    for(const auto *raw:{"SolidColor","LinesColorA","LinesColorB","BokehColor","BokehSecondaryColor"}){
        const QString key=QString::fromLatin1(raw);if(groupForKey(key)!=type)continue;
        const bool lines=key=="LinesColorA" || key=="LinesColorB";
        auto *button=new QPushButton;
        const QString label=key=="LinesColorA"?QObject::tr("Color A"):QObject::tr("Color B");
        const auto set=[button,lines,label](const QString &value){
            if(lines)setLineColorSwatch(button,label,value);else button->setText(value);
        };
        set(draft.value(key).toString());form->addRow(lines?label:key,button);
        const auto get=[button,lines]{return lines?button->property("linesColor").toString():button->text();};
        QObject::connect(button,&QPushButton::clicked,&dialog,[get,set,&dialog]{
            const auto color=QColorDialog::getColor(QColor(get()),&dialog,QObject::tr("Select color"),QColorDialog::ShowAlphaChannel);
            if(color.isValid())set(color.name(QColor::HexArgb));
        });
        readers.push_back([&draft,key,get]{draft.insert(key,get());return true;});
    }
    for(const auto *raw:{"SpectrumGradient","EdgeGlowGradient"}){
        const QString key=QString::fromLatin1(raw);if(groupForKey(key)!=type)continue;
        auto *field=new QPlainTextEdit;field->setMaximumHeight(130);
        QStringList lines;
        for(const auto stop:draft.value(key).toArray()){
            const auto o=stop.toObject();
            lines.append(QString::number(o.value("position").toDouble(),'g',16)+" "+o.value("color").toString());
        }
        field->setPlainText(lines.join('\n'));
        form->addRow(QObject::tr("%1\nposition (0-1) #AARRGGBB").arg(key),field);
        readers.push_back([&draft,key,field]{
            QJsonArray stops;
            for(const auto &line:field->toPlainText().split('\n',Qt::SkipEmptyParts)){
                const auto parts=line.simplified().split(' ');bool ok=false;
                if(parts.size()!=2)return false;
                const double pos=parts[0].toDouble(&ok);if(!ok)return false;
                stops.append(QJsonObject{{"position",pos},{"color",parts[1]}});
            }
            if(!validGradient(stops))return false;
            draft.insert(key,stops);return true;
        });
    }
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        for(const auto &read:readers)if(!read()){
            QMessageBox::warning(&dialog,QObject::tr("Invalid gradient"),QObject::tr("Use sorted positions from 0 to 1, with at least two #AARRGGBB colors."));return;
        }
        if(type!="Spectrum")draft.insert(enableKey(type),1);
        QString error;
        if(!validate(draft,&error)){QMessageBox::warning(&dialog,QObject::tr("Invalid effect"),error);return;}
        dialog.accept();
    });
    if(dialog.exec()!=QDialog::Accepted)return false;
    state=draft;return true;
}
}
#endif
