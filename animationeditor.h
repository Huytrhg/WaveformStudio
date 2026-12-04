#ifndef WFS_ANIMATION_EDITOR_H
#define WFS_ANIMATION_EDITOR_H
#include "effectprojectstate.h"
#include "animationeditorpolicy.h"
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QScrollArea>
#include <QComboBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QToolButton>
#include <QPushButton>
#include <QLabel>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QPainter>
#include <QMouseEvent>
#include <QCloseEvent>
#include <QElapsedTimer>
#include <QPolygon>
#include <QFontMetrics>
#include <QSizePolicy>
#include <functional>
#include <utility>

namespace WfsAnimationUi {
using Position=WfsAnimation::Position;
inline QString timeLabel(qint64 ms){
    return QStringLiteral("%1:%2.%3").arg(ms/60000,2,10,QLatin1Char('0'))
        .arg(ms/1000%60,2,10,QLatin1Char('0')).arg(ms%1000,3,10,QLatin1Char('0'));
}
class Lane final : public QWidget {
public:
    enum Kind { Ruler, Keys, Group, FadeIn, FadeOut };
    Lane(Kind kind,QWidget *parent=nullptr):QWidget(parent),kind_(kind){
        setMinimumWidth(280);setFixedHeight(kind==Ruler?48:kind==Group?28:34);
        if(kind!=Group)setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    }
    std::function<void(Position,bool)> seek;
    void setKeys(const std::vector<WfsAnimation::Key> &keys){if(keys_!=keys){keys_=keys;update();}}
    void setClip(const QString &name,qint64 duration,qint64 fade){
        name_=name;duration_=duration;fade_=fade;update();
    }
    void setDomain(Position maximum){maximum_=std::max<Position>(1,maximum);update();}
    void setPosition(Position p){if(position_!=p){position_=p;update();}}
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.fillRect(rect(),QColor(kind_==Group?"#292d34":"#202328"));
        const int left=10,right=qMax(left+1,width()-11),span=right-left;
        p.setPen(QColor("#373c45"));
        for(int i=0;i<=10;++i){const int x=left+qRound(span*i/10.0);p.drawLine(x,0,x,height());}
        if(kind_==Ruler){
            p.setFont(QFont(p.font().family(),8));p.setPen(QColor("#d3d9e3"));
            const int count=span>=520?4:2;
            for(int i=0;i<=count;++i){
                const auto t=timeLabel(qRound64(double(duration_)*i/count));
                const int x=left+qRound(span*i/double(count)),w=QFontMetrics(p.font()).horizontalAdvance(t);
                p.drawText(qBound(1,x-w/2,qMax(1,width()-w-1)),13,t);
            }
            p.fillRect(QRect(left,20,span+1,19),QColor("#486a96"));p.setPen(QColor("#eef4ff"));
            p.drawText(QRect(left+5,20,qMax(0,span-10),19),Qt::AlignVCenter|Qt::AlignLeft,
                QFontMetrics(p.font()).elidedText(name_,Qt::ElideRight,qMax(0,span-10)));
        }else if(kind_==Keys){
            const int y=height()/2;p.setPen(QColor("#565e69"));p.drawLine(left,y,right,y);
            for(const auto &key:keys_){
                const int x=xFor(key.position);QPolygon d;d<<QPoint(x,y-5)<<QPoint(x+5,y)<<QPoint(x,y+5)<<QPoint(x-5,y);
                const bool active=key.position==position_;
                p.setPen(QColor(active?"#fff0ab":"#abc3e9"));p.setBrush(QColor(active?"#efb85b":"#7398c9"));p.drawPolygon(d);
            }
        }else if(kind_==FadeIn||kind_==FadeOut){
            const int n=qRound(span*WfsAnimation::fraction(fade_,duration_));
            if(n>0){
                const int x=kind_==FadeIn?left:right-n;
                p.fillRect(QRect(x,7,n,20),QColor("#6a5738"));p.setPen(QColor("#e4b66b"));
                p.drawLine(x,kind_==FadeIn?26:7,x+n,kind_==FadeIn?7:26);
            }
        }
        p.setPen(QPen(QColor("#66a8ff"),1));const int x=xFor(position_);p.drawLine(x,0,x,height());
        if(kind_==Ruler){p.setBrush(QColor("#66a8ff"));p.setPen(Qt::NoPen);
            QPolygon tip;tip<<QPoint(x-4,15)<<QPoint(x+4,15)<<QPoint(x,21);p.drawPolygon(tip);}
        p.setPen(QColor("#343941"));p.drawLine(0,height()-1,width(),height()-1);
    }
    void mousePressEvent(QMouseEvent *e) override {
        if(e->button()!=Qt::LeftButton||kind_==Group||!seek)return;
        Position pos=positionFor(e->position().x());dragged_=false;
        if(kind_==Keys){
            int distance=8;
            for(const auto &k:keys_){
                const int d=qAbs(xFor(k.position)-qRound(e->position().x()));
                if(d<distance||(d==distance&&k.position==position_)){distance=d;pos=k.position;}
            }
        }
        seek(pos,false);e->accept();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if(kind_==Ruler&&(e->buttons()&Qt::LeftButton)&&seek){
            dragged_=true;seek(positionFor(e->position().x()),true);e->accept();
        }
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if(kind_==Ruler&&dragged_&&e->button()==Qt::LeftButton&&seek){
            dragged_=false;seek(positionFor(e->position().x()),false);e->accept();
        }
    }
private:
    int xFor(Position p)const{return 10+qRound(qMax(1,width()-21)*double(std::clamp<Position>(p,0,maximum_))/maximum_);}
    Position positionFor(qreal x)const{return std::clamp<Position>(qRound64((x-10)*double(maximum_)/qMax(1,width()-21)),0,maximum_);}
    Kind kind_;bool dragged_=false;Position position_=0,maximum_=WfsAnimation::PositionMax;
    qint64 duration_=1,fade_=0;QString name_;
    std::vector<WfsAnimation::Key> keys_;
};

// Modeless editor for one selected clip. All edits use the existing model
// validation and history; the row UI never writes while updating from playback.
class Panel final : public QDialog {
public:
    using Commit=std::function<bool(const WfsAnimation::Settings &)>;
    using Seek=std::function<qint64(qint64,bool)>;
    Panel(QWidget *parent,quint64 id,const QString &name,const QString &type,
          const QJsonObject &base,qint64 start,qint64 duration,
          const WfsAnimation::Settings &settings,Commit commit,Seek seek)
        :QDialog(parent),id_(id),type_(type),base_(base),start_(start),duration_(duration),
         settings_(settings),commit_(std::move(commit)),seek_(std::move(seek)){
        setObjectName(QStringLiteral("wfsEffectControls"));
        setAttribute(Qt::WA_DeleteOnClose);setModal(false);
        setWindowTitle(tr("Effect Controls - %1").arg(name));resize(1120,510);setMinimumSize(680,350);
        setStyleSheet(QStringLiteral(
            "QDialog {background:#202328;color:#e0e4eb;}"
            "QLabel {color:#d5dae3;}"
            "QToolButton,QPushButton,QComboBox,QSpinBox {background:#30353c;color:#e0e4eb;border:1px solid #454c56;border-radius:3px;padding:3px;}"
            "QToolButton:checked {background:#345b87;color:#ffffff;}"
            "QToolButton:disabled,QPushButton:disabled,QComboBox:disabled,QSpinBox:disabled {color:#808691;background:#272b31;}"
            "QToolButton:hover,QPushButton:hover {border-color:#79a9df;}"));
        auto *outer=new QVBoxLayout(this);outer->setContentsMargins(10,8,10,8);outer->setSpacing(7);
        auto *header=new QHBoxLayout;outer->addLayout(header);
        title_=new QLabel(name);title_->setTextFormat(Qt::PlainText);title_->setStyleSheet("font-weight:600;");
        title_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);header->addWidget(title_,1);
        header->addWidget(new QLabel(tr("Clip time:")));time_=new QLabel;header->addWidget(time_);
        positionInput_=new QDoubleSpinBox;positionInput_->setRange(0,100);positionInput_->setDecimals(2);
        positionInput_->setSuffix("%");positionInput_->setKeyboardTracking(false);
        positionInput_->setObjectName(QStringLiteral("keyframePosition"));
        positionInput_->setToolTip(tr("Exact clip position (0.01% increments)"));header->addWidget(positionInput_);
        connect(positionInput_,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[this](double p){go(qRound64(p*double(maximum())/100.0),false);});
        for(int i=0;i<2;++i){
            auto *b=new QPushButton(i?tr("End"):tr("Start"));b->setAutoDefault(false);
            b->setObjectName(i?QStringLiteral("keyframeEnd"):QStringLiteral("keyframeStart"));header->addWidget(b);
            connect(b,&QPushButton::clicked,this,[this,i]{go(i?maximum():0,false);});
        }
        auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);outer->addWidget(scroll,1);
        auto *body=new QWidget;scroll->setWidget(body);
        grid_=new QGridLayout(body);grid_->setContentsMargins(0,0,0,0);grid_->setSpacing(0);grid_->setColumnStretch(1,1);
        auto *label=new QLabel(tr("Property / Value / Keyframe / Interpolation"));
        label->setContentsMargins(8,0,6,0);label->setMinimumWidth(410);grid_->addWidget(label,row_,0);
        ruler_=addLane(Lane::Ruler);
        if(type_=="Video"){
            group(tr("Motion"));
            for(const auto &s:WfsAnimation::videoSpecs){
                const QString key=QString::fromLatin1(s.key);
                if(key=="VideoOpacity")group(tr("Opacity"));
                addProperty(s.key,key=="VideoX"?tr("Position X"):key=="VideoY"?tr("Position Y"):
                    key=="VideoScale"?tr("Scale"):key=="VideoRotation"?tr("Rotation"):tr("Opacity"),
                    s.minimum,s.maximum,s.initial,key=="VideoRotation"?QStringLiteral(" deg"):QStringLiteral(" %"));
            }
            group(tr("Transition"));
            transition_=new QComboBox;transition_->addItems({tr("Fade through black"),tr("Horizontal wipe through black")});
            transition_->setObjectName(QStringLiteral("transitionType"));
            transition_->setCurrentIndex(settings_.transition);addTransitionRow(tr("Type"),transition_,Lane::Group);
            fadeIn_=new QSpinBox;fadeOut_=new QSpinBox;
            fadeIn_->setObjectName(QStringLiteral("transitionIn"));fadeOut_->setObjectName(QStringLiteral("transitionOut"));
            for(auto *spin:{fadeIn_,fadeOut_}){spin->setSuffix(" ms");spin->setKeyboardTracking(false);}
            inLane_=addTransitionRow(tr("In duration"),fadeIn_,Lane::FadeIn);
            outLane_=addTransitionRow(tr("Out duration"),fadeOut_,Lane::FadeOut);
            connect(transition_,qOverload<int>(&QComboBox::activated),this,[this](int){changeTransition();});
            for(auto *spin:{fadeIn_,fadeOut_})connect(spin,qOverload<int>(&QSpinBox::valueChanged),this,[this](int){changeTransition();});
        }else{
            group(type_);
            for(const auto &s:WfsEffects::integerSpecs){
                const auto key=QString::fromLatin1(s.key);
                if(WfsEffects::animatable(s)&&WfsEffects::groupForKey(key)==type_)addProperty(s.key,key,s.minimum,s.maximum,s.initial,{});
            }
        }
        grid_->setRowStretch(row_,1);
        status_=new QLabel;status_->setWordWrap(true);outer->addWidget(status_);
        auto *footer=new QHBoxLayout;outer->addLayout(footer);
        auto *help=new QLabel(tr("K enables keys. Click diamonds to seek; the diamond button adds/removes a key. One key is constant. R restores the original value."));
        help->setWordWrap(true);footer->addWidget(help,1);
        auto *done=new QPushButton(tr("Close"));done->setAutoDefault(false);connect(done,&QPushButton::clicked,this,&QDialog::close);footer->addWidget(done);
        refreshModel();
    }
    quint64 clipId()const{return id_;}
    QString type()const{return type_;}
    bool live()const{return live_;}
    void retire(){live_=false;close();}
    void syncModel(const QString &name,const QJsonObject &base,qint64 start,qint64 duration,
                   const WfsAnimation::Settings &s,qint64 absolute,bool running){
        if(!live_)return;
        const bool geometry=start_!=start||duration_!=duration||settings_.anchored!=s.anchored;
        if(geometry||settings_!=s||base_!=base||title_->text()!=name){
            if(geometry){exactSeek_=false;lastAbsolute_=-1;}
            title_->setText(name);setWindowTitle(tr("Effect Controls - %1").arg(name));
            base_=base;start_=start;duration_=duration;settings_=s;
            if(transition_)transition_->setCurrentIndex(s.transition);
            refreshModel();
        }
        syncTime(absolute,running,true);
    }
    void syncTime(qint64 absolute,bool running,bool force=false){
        if(!live_)return;
        if(!force&&running&&running_==running&&uiClock_.isValid()&&uiClock_.elapsed()<80)return;
        if(!force&&absolute==lastAbsolute_&&running_==running)return;
        if(running||!exactSeek_||absolute!=seekAbsolute_){
            exactSeek_=false;position_=WfsAnimationEditor::positionAt(settings_,absolute-start_,duration_);
        }
        lastAbsolute_=absolute;running_=running;uiClock_.restart();refreshPosition();
    }
    void setInteractionBlocked(bool blocked){
        if(blocked_!=blocked){blocked_=blocked;refreshPosition();}
    }
    void reject() override {live_=false;QDialog::reject();}
protected:
    void closeEvent(QCloseEvent *e) override {live_=false;QDialog::closeEvent(e);}
private:
    struct Row{
        std::string key;int lo=0,hi=0,initial=0;
        QToolButton *on=nullptr,*prev=nullptr,*diamond=nullptr,*next=nullptr,*reset=nullptr;
        QSpinBox *value=nullptr;QComboBox *easing=nullptr;Lane *lane=nullptr;
    };
    QToolButton *button(QWidget *parent,const QString &text,const QString &tip,bool toggle=false){
        auto *b=new QToolButton(parent);b->setText(text);b->setToolTip(tip);b->setCheckable(toggle);b->setFixedSize(29,26);return b;
    }
    Lane *addLane(Lane::Kind kind){
        auto *lane=new Lane(kind);grid_->addWidget(lane,row_++,1);lanes_.push_back(lane);
        lane->seek=[this](Position p,bool drag){go(p,drag);};return lane;
    }
    void group(const QString &name){
        auto *label=new QLabel(name);label->setTextFormat(Qt::PlainText);label->setContentsMargins(7,0,0,0);
        label->setStyleSheet("background:#30353c;font-weight:600;");label->setFixedHeight(28);
        grid_->addWidget(label,row_,0);addLane(Lane::Group);
    }
    void addProperty(const char *key,const QString &label,int lo,int hi,int initial,const QString &suffix){
        Row r;r.key=key;r.lo=lo;r.hi=hi;r.initial=initial;
        auto *left=new QWidget;left->setFixedHeight(34);auto *box=new QHBoxLayout(left);
        box->setContentsMargins(5,1,5,1);box->setSpacing(3);
        r.on=button(left,"K",tr("Enable/disable keys; disabling restores the original value"),true);box->addWidget(r.on);
        auto *name=new QLabel(label);name->setToolTip(label);name->setMinimumWidth(100);box->addWidget(name,1);
        r.value=new QSpinBox(left);r.value->setRange(lo,hi);r.value->setSuffix(suffix);
        r.value->setKeyboardTracking(false);r.value->setMinimumWidth(82);box->addWidget(r.value);
        r.prev=button(left,QStringLiteral("\u2039"),tr("Previous keyframe"));
        r.diamond=button(left,QStringLiteral("\u25c7"),tr("Add or remove key at playhead"));
        r.next=button(left,QStringLiteral("\u203a"),tr("Next keyframe"));r.reset=button(left,"R",tr("Reset property / remove all keys"));
        const auto id=QString::fromLatin1(key);
        r.on->setObjectName(id+".enabled");r.value->setObjectName(id+".value");
        r.prev->setObjectName(id+".previous");r.next->setObjectName(id+".next");
        r.diamond->setObjectName(id+".key");r.reset->setObjectName(id+".reset");
        for(auto *b:{r.prev,r.diamond,r.next,r.reset})box->addWidget(b);
        r.easing=new QComboBox(left);r.easing->addItems({tr("Linear"),tr("Smooth"),tr("Hold")});
        r.easing->setObjectName(id+".easing");r.easing->setToolTip(tr("Interpolation from this key to the next"));box->addWidget(r.easing);
        grid_->addWidget(left,row_,0);r.lane=addLane(Lane::Keys);
        const auto i=rows_.size();rows_.push_back(r);
        connect(r.on,&QToolButton::clicked,this,[this,i](bool on){
            if(!editable()){refreshPosition();return;}
            if(on)put(i,sampled(rows_[i]),0);else clear(i);
        });
        connect(r.prev,&QToolButton::clicked,this,[this,i]{navigate(i,false);});
        connect(r.next,&QToolButton::clicked,this,[this,i]{navigate(i,true);});
        connect(r.diamond,&QToolButton::clicked,this,[this,i]{
            if(!editable())return;
            const auto &r=rows_[i];auto draft=settings_;
            if(WfsAnimationEditor::erase(draft,r.key,position_))apply(std::move(draft));
            else put(i,sampled(r),0);
        });
        connect(r.reset,&QToolButton::clicked,this,[this,i]{clear(i);});
        connect(r.value,qOverload<int>(&QSpinBox::valueChanged),this,[this,i](int value){
            if(!editable()){refreshPosition();return;}
            const auto *k=WfsAnimationEditor::exact(settings_,rows_[i].key,position_);
            put(i,value,k?k->easing:0);
        });
        connect(r.easing,qOverload<int>(&QComboBox::activated),this,[this,i](int easing){
            if(editable())if(const auto *k=WfsAnimationEditor::exact(settings_,rows_[i].key,position_))put(i,k->value,easing);
        });
    }
    Lane *addTransitionRow(const QString &name,QWidget *control,Lane::Kind kind){
        auto *left=new QWidget;left->setFixedHeight(kind==Lane::Group?28:34);
        auto *layout=new QHBoxLayout(left);layout->setContentsMargins(8,1,5,1);
        layout->addWidget(new QLabel(name));layout->addStretch();layout->addWidget(control);grid_->addWidget(left,row_,0);return addLane(kind);
    }
    Position maximum()const{return WfsAnimation::domainEnd(settings_,duration_);}
    bool editable()const{return live_&&!running_&&!blocked_&&lastAbsolute_>=start_&&lastAbsolute_<start_+duration_;}
    int sampled(const Row &r)const{
        const auto initial=type_=="Video"?r.initial:base_.value(QString::fromStdString(r.key)).toInt(r.initial);
        return qBound(r.lo,int(std::lround(WfsAnimation::sample(settings_,r.key,position_,initial))),r.hi);
    }
    void go(Position p,bool coalesced){
        if(!live_||blocked_)return;
        p=std::clamp<Position>(p,0,maximum());
        const auto target=start_+WfsAnimationEditor::seekLocal(settings_,p,duration_);
        const auto actual=seek_(target,coalesced);
        if(!live_||actual<0)return;
        if(actual==target){position_=p;exactSeek_=true;seekAbsolute_=target;}
        else{exactSeek_=false;position_=WfsAnimationEditor::positionAt(settings_,actual-start_,duration_);}
        lastAbsolute_=actual;running_=false;refreshPosition();
    }
    void navigate(std::size_t i,bool next){
        const auto p=WfsAnimationEditor::neighbor(settings_,rows_[i].key,position_,next,maximum());
        if(p>=0)go(p,false);
    }
    void put(std::size_t i,int value,int easing){
        if(!editable())return;const auto &r=rows_[i];auto draft=settings_;
        if(!WfsAnimationEditor::put(draft,r.key,position_,value,easing,r.lo,r.hi)){
            refreshPosition();QMessageBox::warning(this,tr("Key limit"),tr("Maximum 256 keys per property."));return;
        }
        apply(std::move(draft));
    }
    void clear(std::size_t i){
        if(!editable())return;auto draft=settings_;draft.curves.erase(rows_[i].key);apply(std::move(draft));
    }
    void changeTransition(){
        if(!editable()){refreshModel();return;}
        auto draft=settings_;draft.fadeIn=fadeIn_->value();draft.fadeOut=fadeOut_->value();
        draft.transition=(draft.fadeIn||draft.fadeOut)?transition_->currentIndex():0;apply(std::move(draft));
    }
    void apply(WfsAnimation::Settings draft){
        if(!editable())return;
        if(draft!=settings_){
            if(!WfsEffects::validateAnimation(type_,draft)||!commit_(draft)){refreshModel();return;}
            if(!live_)return;settings_=std::move(draft);
        }
        refreshModel();
    }
    void refreshModel(){
        position_=std::clamp<Position>(position_,0,maximum());
        for(auto *lane:lanes_)lane->setDomain(maximum());
        for(auto &r:rows_){
            std::vector<WfsAnimation::Key> visible;
            const auto it=settings_.curves.find(r.key);
            if(it!=settings_.curves.end())for(const auto &key:it->second)
                if(WfsAnimation::visibleKey(settings_,key,duration_))visible.push_back(key);
            r.lane->setKeys(visible);
        }
        ruler_->setClip(title_->text(),duration_,0);
        if(transition_){
            const QSignalBlocker a(transition_),b(fadeIn_),c(fadeOut_);
            fadeIn_->setRange(0,int(duration_));fadeOut_->setRange(0,int(duration_));
            fadeIn_->setValue(int(std::min<std::int64_t>(settings_.fadeIn,duration_)));
            fadeOut_->setValue(int(std::min<std::int64_t>(settings_.fadeOut,duration_)));
            if(settings_.fadeIn||settings_.fadeOut)transition_->setCurrentIndex(settings_.transition);
            inLane_->setClip({},duration_,settings_.fadeIn);outLane_->setClip({},duration_,settings_.fadeOut);
        }
        refreshPosition();
    }
    void refreshPosition(){
        if(!live_)return;const bool enabled=editable();
        for(auto *lane:lanes_)lane->setPosition(position_);
        time_->setText(timeLabel(qRound64(double(duration_)*position_/maximum()))+" / "+timeLabel(duration_));
        {const QSignalBlocker b(positionInput_);positionInput_->setValue(100.0*position_/maximum());positionInput_->setEnabled(!blocked_);}
        for(auto &r:rows_){
            const QSignalBlocker a(r.on),b(r.value),c(r.easing);
            const auto *key=WfsAnimationEditor::exact(settings_,r.key,position_);const bool active=settings_.curves.count(r.key)!=0;
            r.on->setChecked(active);r.on->setEnabled(enabled);r.value->setValue(sampled(r));r.value->setEnabled(enabled);
            r.prev->setEnabled(!blocked_&&WfsAnimationEditor::neighbor(settings_,r.key,position_,false,maximum())>=0);
            r.next->setEnabled(!blocked_&&WfsAnimationEditor::neighbor(settings_,r.key,position_,true,maximum())>=0);
            r.diamond->setText(key?QStringLiteral("\u25c6"):QStringLiteral("\u25c7"));
            if(r.diamond->property("atKey").toBool()!=bool(key)){
                r.diamond->setProperty("atKey",bool(key));
                r.diamond->setStyleSheet(key?"color:#ffd68a;border-color:#ffd68a":"");
            }
            r.diamond->setEnabled(enabled);r.reset->setEnabled(enabled&&active);
            r.easing->setCurrentIndex(key?key->easing:0);r.easing->setEnabled(enabled&&key);
        }
        if(transition_){transition_->setEnabled(enabled);fadeIn_->setEnabled(enabled);fadeOut_->setEnabled(enabled);}
        if(status_)status_->setText(blocked_?tr("Finish the Timeline gesture first."):
            running_?tr("Playing - pause or click the ruler to edit."):
            !enabled?tr("Playhead outside this clip - click the ruler or a keyframe to seek."):
            tr("Changes apply immediately; use Timeline Undo/Redo. End key seeks to the last playable millisecond."));
    }
    quint64 id_;QString type_;QJsonObject base_;qint64 start_,duration_;
    WfsAnimation::Settings settings_;Commit commit_;Seek seek_;
    bool live_=true,running_=false,exactSeek_=false,blocked_=false;Position position_=0;int row_=0;
    qint64 lastAbsolute_=-1,seekAbsolute_=-1;QElapsedTimer uiClock_;
    QGridLayout *grid_=nullptr;QLabel *title_=nullptr,*time_=nullptr,*status_=nullptr;
    QDoubleSpinBox *positionInput_=nullptr;
    Lane *ruler_=nullptr,*inLane_=nullptr,*outLane_=nullptr;
    QComboBox *transition_=nullptr;QSpinBox *fadeIn_=nullptr,*fadeOut_=nullptr;
    std::vector<Row> rows_;std::vector<Lane*> lanes_;
};
}
#endif
