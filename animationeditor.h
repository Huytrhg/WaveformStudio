#ifndef WFS_ANIMATION_EDITOR_H
#define WFS_ANIMATION_EDITOR_H
#include "effectprojectstate.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QComboBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QMessageBox>

namespace WfsAnimationUi {
inline bool edit(QWidget *parent,const QString &name,const QString &type,const QJsonObject &base,
                 qint64 duration,int currentPosition,WfsAnimation::Settings &settings)
{
    const bool video=type=="Video";
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Animation: %1").arg(name));dialog.resize(520,540);
    auto draft=settings;
    auto *layout=new QVBoxLayout(&dialog);
    auto *hint=new QLabel(QObject::tr("Choose a property. Add or update a key at a percentage of the clip duration. "
        "One key sets a constant value; two or more animate it. Use Remove or Clear to restore the base value. "
        "Press OK to commit all changes."));
    hint->setWordWrap(true);layout->addWidget(hint);
    auto *form=new QFormLayout;layout->addLayout(form);
    auto *property=new QComboBox;form->addRow(QObject::tr("Property"),property);
    struct Choice{std::string key;int lo,hi,initial;};
    std::vector<Choice> choices;
    const auto add=[&](const char *key,int lo,int hi,int initial){
        choices.push_back({key,lo,hi,initial});property->addItem(QString::fromLatin1(key));
    };
    if(video){
        for(const auto &s:WfsAnimation::videoSpecs)add(s.key,s.minimum,s.maximum,s.initial);
    }else{
        for(const auto &s:WfsEffects::integerSpecs)
            if(WfsEffects::animatable(s) && WfsEffects::groupForKey(QString::fromLatin1(s.key))==type)
                add(s.key,s.minimum,s.maximum,base.value(QString::fromLatin1(s.key)).toInt(s.initial));
    }
    if(choices.empty())return false;
    auto *position=new QDoubleSpinBox;position->setRange(0,100);position->setDecimals(2);position->setSuffix("%");
    position->setValue(currentPosition/100.0);form->addRow(QObject::tr("Clip position"),position);
    auto *time=new QLabel;form->addRow(QObject::tr("Clip time"),time);
    auto *value=new QSpinBox;form->addRow(QObject::tr("Value"),value);
    auto *easing=new QComboBox;easing->addItems({"Linear","Smooth (ease in/out)","Hold"});form->addRow(QObject::tr("To next key"),easing);
    auto *keys=new QListWidget;layout->addWidget(keys,1);
    auto *buttonsRow=new QHBoxLayout;layout->addLayout(buttonsRow);
    auto *put=new QPushButton(QObject::tr("Add / Update"));auto *remove=new QPushButton(QObject::tr("Remove"));
    auto *clear=new QPushButton(QObject::tr("Clear property"));auto *atPlayhead=new QPushButton(QObject::tr("At Playhead"));
    for(auto *button:{put,remove,clear,atPlayhead})buttonsRow->addWidget(button);
    const auto choice=[&]()->const Choice&{return choices[std::size_t(property->currentIndex())];};
    const auto pos=[&]{return int(std::lround(position->value()*100));};
    const auto refresh=[&]{
        keys->clear();const auto &c=choice();value->setRange(c.lo,c.hi);
        value->setValue(int(std::lround(WfsAnimation::sample(draft,c.key,pos(),c.initial))));
        const auto it=draft.curves.find(c.key);
        if(it!=draft.curves.end())for(const auto &k:it->second){
            auto *item=new QListWidgetItem(QString("%1%  |  %2  |  %3").arg(k.position/100.0,0,'f',2)
                .arg(k.value).arg(easing->itemText(k.easing)),keys);
            item->setData(Qt::UserRole,k.position);
        }
        time->setText(QString::number(duration*position->value()/100000.0,'f',3)+" s");
    };
    QObject::connect(property,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,[&]{refresh();});
    QObject::connect(position,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&]{
        const auto &c=choice();value->setValue(int(std::lround(WfsAnimation::sample(draft,c.key,pos(),c.initial))));
        time->setText(QString::number(duration*position->value()/100000.0,'f',3)+" s");
    });
    QObject::connect(keys,&QListWidget::itemClicked,&dialog,[&](QListWidgetItem *item){
        const int p=item->data(Qt::UserRole).toInt();
        const auto it=draft.curves.find(choice().key);if(it==draft.curves.end())return;
        for(const auto &k:it->second)if(k.position==p){
            position->setValue(p/100.0);value->setValue(k.value);easing->setCurrentIndex(k.easing);break;
        }
    });
    QObject::connect(put,&QPushButton::clicked,&dialog,[&]{
        auto &curve=draft.curves[choice().key];
        const int p=pos();
        const auto it=std::lower_bound(curve.begin(),curve.end(),p,[](const auto &k,int n){return k.position<n;});
        const WfsAnimation::Key k{p,value->value(),easing->currentIndex()};
        if(it!=curve.end() && it->position==p)*it=k;
        else if(curve.size()<256)curve.insert(it,k);
        else {QMessageBox::warning(&dialog,QObject::tr("Key limit"),QObject::tr("Maximum 256 keys per property."));return;}
        refresh();
    });
    QObject::connect(remove,&QPushButton::clicked,&dialog,[&]{
        const auto *item=keys->currentItem();if(!item)return;
        const int p=item->data(Qt::UserRole).toInt();auto it=draft.curves.find(choice().key);
        if(it!=draft.curves.end()){
            auto &curve=it->second;curve.erase(std::remove_if(curve.begin(),curve.end(),[&](const auto &k){return k.position==p;}),curve.end());
            if(curve.empty())draft.curves.erase(it);
        }
        refresh();
    });
    QObject::connect(clear,&QPushButton::clicked,&dialog,[&]{draft.curves.erase(choice().key);refresh();});
    QObject::connect(atPlayhead,&QPushButton::clicked,&dialog,[&]{position->setValue(currentPosition/100.0);});
    QSpinBox *fadeIn=nullptr,*fadeOut=nullptr;QComboBox *transition=nullptr;
    if(video){
        auto *transForm=new QFormLayout;layout->addLayout(transForm);
        fadeIn=new QSpinBox;fadeOut=new QSpinBox;
        for(auto *spin:{fadeIn,fadeOut}){spin->setRange(0,int(duration));spin->setSuffix(" ms");}
        fadeIn->setValue(int(std::min<std::int64_t>(draft.fadeIn,duration)));
        fadeOut->setValue(int(std::min<std::int64_t>(draft.fadeOut,duration)));
        transition=new QComboBox;transition->addItems({"Fade through black","Horizontal wipe through black"});
        transition->setCurrentIndex(draft.transition);
        transForm->addRow(QObject::tr("Transition"),transition);
        transForm->addRow(QObject::tr("In duration"),fadeIn);transForm->addRow(QObject::tr("Out duration"),fadeOut);
    }
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        if(video){
            draft.fadeIn=fadeIn->value();draft.fadeOut=fadeOut->value();
            draft.transition=(draft.fadeIn || draft.fadeOut)?transition->currentIndex():0;
        }
        if(!WfsEffects::validateAnimation(type,draft))return;
        dialog.accept();
    });
    refresh();
    if(dialog.exec()!=QDialog::Accepted)return false;
    settings=std::move(draft);return true;
}
}
#endif
