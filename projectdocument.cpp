#include "projectdocument.h"
#include "effectprojectstate.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QSet>
#include <cmath>

namespace WfsProject {
namespace {
constexpr qint64 MaxBytes = 16 * 1024 * 1024;
QString q(const std::string &s) { return QString::fromUtf8(s.data(), int(s.size())); }
std::string s(const QString &v) { return v.toUtf8().toStdString(); }
bool fail(QString *error, const QString &text) { if (error) *error = text; return false; }
QString absolute(const QString &path) { return QDir::cleanPath(QFileInfo(path).absoluteFilePath()); }
QJsonObject pathJson(const std::string &value, const QString &projectPath)
{
    if (value.empty()) return {{"relative", ""}, {"absolute", ""}};
    const QString full = absolute(q(value));
    const QString relative = QFileInfo(projectPath).absoluteDir().relativeFilePath(full);
    return {{"relative", QDir::isAbsolutePath(relative) ? QString() : relative}, {"absolute", full}};
}
struct Reader {
    QString error, projectPath;
    bool bad(const QString &text) { if (error.isEmpty()) error = text; return false; }
    bool text(const QJsonValue &v, std::string &out, bool allowEmpty = false) {
        if (!v.isString()) return bad("A required text field is missing or has the wrong type.");
        out = s(v.toString());
        return validText(out, allowEmpty) || bad("Invalid text or path in project.");
    }
    bool number(const QJsonValue &v, Time &out, Time maximum = MaxTime) {
        if (!v.isDouble()) return bad("A required integer field is missing or has the wrong type.");
        const double n = v.toDouble();
        if (!std::isfinite(n) || n < 0 || n > double(maximum) || std::floor(n) != n)
            return bad("Project time/count must be a nonnegative integer within its limit.");
        out = static_cast<Time>(n); return true;
    }
    bool boolean(const QJsonValue &v, bool &out) {
        if (!v.isBool()) return bad("A required track state is not a boolean.");
        out = v.toBool(); return true;
    }
    bool id(const QJsonValue &v, std::uint64_t &out) {
        if (!v.isString()) return bad("Clip IDs must be decimal strings.");
        const QString str = v.toString();
        if (str.isEmpty() || str.size() > 20 || (str.size() > 1 && str.startsWith('0')))
            return bad("Invalid clip ID.");
        for (const QChar c : str) if (c < QLatin1Char('0') || c > QLatin1Char('9')) return bad("Invalid clip ID.");
        bool ok = false; const quint64 value = str.toULongLong(&ok);
        if (!ok) return bad("Clip ID overflow.");
        out = value; return true;
    }
    bool path(const QJsonValue &v, std::string &out) {
        if (!v.isObject()) return bad("Source path must contain relative and absolute fields.");
        std::string rel, abs;
        const auto obj = v.toObject();
        if (!text(obj.value("relative"), rel, true) || !text(obj.value("absolute"), abs, true)) return false;
        if (rel.empty() && abs.empty()) { out.clear(); return true; }
        if ((!rel.empty() && QDir::isAbsolutePath(q(rel))) ||
            (!abs.empty() && !QDir::isAbsolutePath(q(abs)))) return bad("Invalid local source path.");
        const QString candidate = rel.empty() ? q(abs) :
            QDir::cleanPath(QFileInfo(projectPath).absoluteDir().absoluteFilePath(q(rel)));
        // Prefer a relocated project folder; fall back to the original source when it exists.
        out = s(!QFileInfo(candidate).isFile() && !abs.empty() && QFileInfo(q(abs)).isFile() ? q(abs) : candidate);
        return true;
    }
};
QJsonObject animationJson(const WfsAnimation::Settings &s)
{
    QJsonObject curves;
    for(const auto &curve:s.curves){
        QJsonArray keys;
        for(const auto &k:curve.second)keys.append(QJsonObject{{"position",double(k.position)},{"value",k.value},{"easing",k.easing}});
        curves.insert(q(curve.first),keys);
    }
    QJsonObject result{{"curves",curves},{"fadeIn",double(s.fadeIn)},{"fadeOut",double(s.fadeOut)},{"transition",s.transition}};
    if(s.anchored&&!s.curves.empty())result.insert("anchored",true);
    return result;
}
bool readAnimation(const QJsonValue &value,WfsAnimation::Settings &s,bool allowAnchored)
{
    if(!value.isObject())return false;
    const auto obj=value.toObject();
    if(!obj.value("curves").isObject())return false;
    if(obj.contains("anchored")){
        if(!allowAnchored||!obj.value("anchored").isBool()||!obj.value("anchored").toBool())return false;
        s.anchored=true;
    }
    const auto integer=[](const QJsonValue &v,int minimum,int maximum,int &out){
        if(!v.isDouble())return false;
        const double n=v.toDouble();
        if(!std::isfinite(n) || n<minimum || n>maximum || std::floor(n)!=n)return false;
        out=int(n);return true;
    };
    int in=0,out=0;
    if(!integer(obj.value("fadeIn"),0,int(MaxTime),in) || !integer(obj.value("fadeOut"),0,int(MaxTime),out) ||
        !integer(obj.value("transition"),0,1,s.transition))return false;
    s.fadeIn=in;s.fadeOut=out;
    const auto curves=obj.value("curves").toObject();
    if(curves.size()>128)return false;
    for(auto it=curves.begin();it!=curves.end();++it){
        if(!it.value().isArray())return false;
        const auto a=it.value().toArray();
        if(a.isEmpty() || a.size()>256)return false;
        auto &keys=s.curves[it.key().toStdString()];
        for(const auto &v:a){
            if(!v.isObject())return false;
            const auto k=v.toObject();WfsAnimation::Key key;
            const auto position=k.value("position");
            const double p=position.toDouble();
            const auto lower=s.anchored?-WfsAnimation::TimePositionLimit:0;
            const auto upper=s.anchored?WfsAnimation::TimePositionLimit:WfsAnimation::PositionMax;
            if(!position.isDouble()||!std::isfinite(p)||p<lower||p>upper||std::floor(p)!=p ||
               !integer(k.value("value"),-180,300,key.value) ||
               !integer(k.value("easing"),0,2,key.easing))return false;
            key.position=WfsAnimation::Position(p);
            keys.push_back(key);
        }
    }
    return true;
}
QJsonObject clipJson(const Clip &c, const QString &path, bool audio, bool effects)
{
    const auto &r = c.timing;
    QJsonObject result{{"id", QString::number(qulonglong(c.id))}, {"name", q(c.name)}, {"source", pathJson(c.path,path)},
        {"color", q(c.color)}, {"start", double(r.start)}, {"duration", double(r.duration)},
        {"sourceIn", double(r.sourceIn)}, {"sourceDuration", double(r.sourceDuration)}};
    if (audio) {
        result.insert("fadeIn",double(c.fadeIn));result.insert("fadeOut",double(c.fadeOut));
        result.insert("audioDetached",c.audioDetached);
    }
    if(effects && !c.effectType.empty()){
        result.insert("effectType",q(c.effectType));
        result.insert("effectProperties",WfsEffects::propertiesForStorage(
            QJsonDocument::fromJson(QByteArray::fromStdString(c.effectJson)).object()));
    }
    if(!c.animation.empty())result.insert("animation",animationJson(c.animation));
    if(c.linkedId)result.insert("linkedId",QString::number(qulonglong(c.linkedId)));
    return result;
}
QString identity(const QString &path)
{
    QFileInfo info(path); QString value = info.canonicalFilePath();
    if (value.isEmpty()) value = absolute(path);
#ifdef Q_OS_WIN
    value = value.toCaseFolded();
#endif
    return value;
}
}
QByteArray encode(const Document &doc, const QString &projectPath)
{
    QJsonArray tracks, media;
    const bool typed = std::any_of(doc.timeline.tracks.begin(),doc.timeline.tracks.end(),
        [](const auto &track){ return !track.kind.empty(); });
    const bool effectClips=std::any_of(doc.timeline.tracks.begin(),doc.timeline.tracks.end(),[](const auto &t){
        return std::any_of(t.clips.begin(),t.clips.end(),[](const auto &c){return !c.effectType.empty();});
    });
    const bool animation=std::any_of(doc.timeline.tracks.begin(),doc.timeline.tracks.end(),[](const auto &t){
        return std::any_of(t.clips.begin(),t.clips.end(),[](const auto &c){return !c.animation.empty();});
    });
    const bool anchored=std::any_of(doc.timeline.tracks.begin(),doc.timeline.tracks.end(),[](const auto &t){
        return std::any_of(t.clips.begin(),t.clips.end(),[](const auto &c){return c.animation.anchored&&!c.animation.curves.empty();});
    });
    const bool linked=std::any_of(doc.media.begin(),doc.media.end(),[](const auto &m){return m.hasAudio>=0;}) ||
        std::any_of(doc.timeline.tracks.begin(),doc.timeline.tracks.end(),[](const auto &t){
            return std::any_of(t.clips.begin(),t.clips.end(),[](const auto &c){return c.linkedId!=0;});
        });
    const bool audio = linked || animation || effectClips || std::any_of(doc.timeline.tracks.begin(),doc.timeline.tracks.end(),
        [](const auto &t){
            return t.volume!=100 || t.solo || std::any_of(t.clips.begin(),t.clips.end(),
                [](const auto &c){return c.fadeIn!=0 || c.fadeOut!=0 || c.audioDetached;});
        });
    for (const auto &t : doc.timeline.tracks) {
        QJsonArray clips; for (const auto &c : t.clips) clips.append(clipJson(c,projectPath,audio,effectClips));
        QJsonObject track{{"name",q(t.name)}, {"color",q(t.color)}, {"locked",t.locked},
            {"visible",t.visible}, {"enabled",t.enabled}, {"clips",clips}};
        if (typed || audio) track.insert("kind",q(effectiveTrackKind(t)));
        if (audio) {track.insert("volume",t.volume);track.insert("solo",t.solo);}
        tracks.append(track);
    }
    for (const auto &m : doc.media){
        QJsonObject item{{"name",q(m.name)}, {"source",pathJson(m.path,projectPath)},
            {"kind",q(m.kind)}, {"duration",double(m.duration)}};
        if(m.hasAudio>=0)item.insert("hasAudio",m.hasAudio!=0);
        media.append(item);
    }
    const auto &t = doc.timeline;
    const QJsonObject timeline{{"tracks",tracks}, {"duration",double(t.duration)},
        {"playhead",double(t.playhead)}, {"zoom",t.zoom}, {"selectedId",QString::number(qulonglong(t.selectedId))},
        {"scrollX",t.scrollX}, {"scrollY",t.scrollY}};
    const bool hasEffects = !doc.effectsJson.empty();
    QJsonObject root{{"format","WaveformStudio.Project"}, {"version",anchored?AnchoredAnimationSchemaVersion:linked?LinkedMediaSchemaVersion:(animation?AnimationSchemaVersion:(effectClips?EffectClipSchemaVersion:(audio?AudioSchemaVersion:(typed?TrackSchemaVersion:(hasEffects?EffectSchemaVersion:SchemaVersion)))))},
        {"scope",hasEffects?"timeline-media-effects":"timeline-media"}, {"media",media}, {"timeline",timeline},
        {"preview",QJsonObject{{"source",pathJson(doc.previewPath,projectPath)},
                               {"position",double(doc.previewPosition)}}}};
    if (hasEffects)
        root.insert("effects",WfsEffects::propertiesForStorage(
            QJsonDocument::fromJson(QByteArray::fromStdString(doc.effectsJson)).object()));
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

bool decode(const QByteArray &json, const QString &path, Document *out, QString *error)
{
    if (error) error->clear();
    if (!out) return fail(error,"No output document supplied.");
    if (json.size() > MaxBytes) return fail(error,"Project exceeds the 16 MiB limit.");
    QJsonParseError parse; const QJsonDocument parsed = QJsonDocument::fromJson(json,&parse);
    if (parse.error != QJsonParseError::NoError || !parsed.isObject())
        return fail(error,"Invalid project JSON: " + parse.errorString());
    const QJsonObject root = parsed.object();
    const bool legacy = root.value("version")==QJsonValue(SchemaVersion) &&
        root.value("scope")==QJsonValue("timeline-media") && !root.contains("effects");
    const bool anchored=root.value("version")==QJsonValue(AnchoredAnimationSchemaVersion);
    const bool linked=anchored||root.value("version")==QJsonValue(LinkedMediaSchemaVersion);
    const bool animation=linked || root.value("version")==QJsonValue(AnimationSchemaVersion);
    const bool effectClips=animation || root.value("version")==QJsonValue(EffectClipSchemaVersion);
    const bool audio = effectClips || root.value("version")==QJsonValue(AudioSchemaVersion);
    const bool typed = audio || root.value("version")==QJsonValue(TrackSchemaVersion);
    const bool withEffects = (typed || root.value("version")==QJsonValue(EffectSchemaVersion)) &&
        root.value("scope")==QJsonValue("timeline-media-effects");
    const bool typedWithoutEffects = typed && root.value("scope")==QJsonValue("timeline-media") && !root.contains("effects");
    if (root.value("format") != QJsonValue("WaveformStudio.Project") ||
        (!legacy && !withEffects && !typedWithoutEffects))
        return fail(error,"Unsupported project format, scope or version. No data was changed.");
    if (withEffects && !root.value("effects").isObject())
        return fail(error,"Missing effect configuration.");
    if (withEffects && !WfsEffects::validate(root.value("effects").toObject(),error)) return false;
    if (!root.value("timeline").isObject() || !root.value("media").isArray() || !root.value("preview").isObject())
        return fail(error,"Missing project sections.");
    Reader r; r.projectPath = path;
    Document doc;
    if (withEffects) doc.effectsJson=QJsonDocument(WfsEffects::withSpectrumSensitivityDefault(
        root.value("effects").toObject())).toJson(QJsonDocument::Compact).toStdString();
    const auto t = root.value("timeline").toObject();
    Time x=0, y=0;
    if (!r.number(t.value("duration"),doc.timeline.duration) || !r.number(t.value("playhead"),doc.timeline.playhead) ||
        !r.id(t.value("selectedId"),doc.timeline.selectedId) || !r.number(t.value("scrollX"),x,16777215) ||
        !r.number(t.value("scrollY"),y,16777215)) return fail(error,r.error);
    doc.timeline.scrollX=int(x); doc.timeline.scrollY=int(y);
    if (!t.value("zoom").isDouble() || !t.value("tracks").isArray()) return fail(error,"Invalid Timeline zoom/tracks.");
    doc.timeline.zoom=t.value("zoom").toDouble();
    const auto tracks = t.value("tracks").toArray(), media = root.value("media").toArray();
    if (tracks.size() > int(MaxTracks) || media.size() > int(MaxMedia)) return fail(error,"Project object count exceeds limits.");
    std::size_t count=0;
    for (const auto tv : tracks) {
        if (!tv.isObject()) return fail(error,"Track is not an object.");
        const auto to = tv.toObject(); Track track;
        if (!r.text(to.value("name"),track.name) || !r.text(to.value("color"),track.color) ||
            !r.boolean(to.value("locked"),track.locked) || !r.boolean(to.value("visible"),track.visible) ||
            !r.boolean(to.value("enabled"),track.enabled)) return fail(error,r.error);
        if (typed) {
            if (!r.text(to.value("kind"),track.kind) || !validTrackKind(track.kind))
                return fail(error,"Invalid or missing track type.");
        } else if (to.contains("kind")) return fail(error,"Track type requires schema v3.");
        if (!audio && (to.contains("volume") || to.contains("solo")))
            return fail(error,"Audio mixer data requires schema v4.");
        if (audio) {
            Time volume=0;
            if (!r.number(to.value("volume"),volume,200) || !r.boolean(to.value("solo"),track.solo))
                return fail(error,r.error);
            track.volume=int(volume);
        }
        if (!to.value("clips").isArray()) return fail(error,"Missing clips array.");
        const auto clips=to.value("clips").toArray();
        if (std::size_t(clips.size()) > MaxClips-count) return fail(error,"Project exceeds 10000 clips.");
        count+=std::size_t(clips.size());
        for (const auto cv : clips) {
            if (!cv.isObject()) return fail(error,"Clip is not an object.");
            const auto co=cv.toObject(); Clip clip;
            if (!r.id(co.value("id"),clip.id) || !r.text(co.value("name"),clip.name) ||
                !r.path(co.value("source"),clip.path) || !r.text(co.value("color"),clip.color) ||
                !r.number(co.value("start"),clip.timing.start) || !r.number(co.value("duration"),clip.timing.duration) ||
                !r.number(co.value("sourceIn"),clip.timing.sourceIn) ||
                !r.number(co.value("sourceDuration"),clip.timing.sourceDuration)) return fail(error,r.error);
            if (!audio && (co.contains("fadeIn") || co.contains("fadeOut") || co.contains("audioDetached")))
                return fail(error,"Audio clip data requires schema v4.");
            if (audio && (!r.number(co.value("fadeIn"),clip.fadeIn) ||
                !r.number(co.value("fadeOut"),clip.fadeOut) ||
                !r.boolean(co.value("audioDetached"),clip.audioDetached))) return fail(error,r.error);
            if(co.contains("effectType") || co.contains("effectProperties")){
                if(!effectClips || !r.text(co.value("effectType"),clip.effectType) ||
                    clip.effectType.empty() || !co.value("effectProperties").isObject())
                    return fail(error,"Invalid effect clip configuration.");
                const auto properties=co.value("effectProperties").toObject();
                if(!WfsEffects::validate(properties,error))return false;
                clip.effectJson=QJsonDocument(WfsEffects::withSpectrumSensitivityDefault(properties))
                    .toJson(QJsonDocument::Compact).toStdString();
            }
            if(co.contains("animation")){
                if(!animation || !readAnimation(co.value("animation"),clip.animation,anchored) ||
                    !WfsEffects::validateAnimation(clip.effectType.empty()?QStringLiteral("Video"):q(clip.effectType),clip.animation))
                    return fail(error,"Invalid animation data.");
            }
            if(co.contains("linkedId") && (!linked || !r.id(co.value("linkedId"),clip.linkedId) || !clip.linkedId))
                return fail(error,"Invalid linked clip ID.");
            track.clips.push_back(std::move(clip));
        }
        doc.timeline.tracks.push_back(std::move(track));
    }
    for (const auto mv : media) {
        if (!mv.isObject()) return fail(error,"Media asset is not an object.");
        const auto mo=mv.toObject(); Media m;
        if (!r.text(mo.value("name"),m.name) || !r.path(mo.value("source"),m.path) ||
            !r.text(mo.value("kind"),m.kind) || !r.number(mo.value("duration"),m.duration)) return fail(error,r.error);
        if(mo.contains("hasAudio")){
            if(!linked || !mo.value("hasAudio").isBool())return fail(error,"Invalid media audio metadata.");
            m.hasAudio=mo.value("hasAudio").toBool()?1:0;
        }
        doc.media.push_back(std::move(m));
    }
    const auto preview=root.value("preview").toObject();
    if (!r.path(preview.value("source"),doc.previewPath) || !r.number(preview.value("position"),doc.previewPosition))
        return fail(error,r.error);
    std::string reason;
    if (!validate(doc,&reason)) return fail(error,q(reason));
    *out=std::move(doc); // All checks succeeded; caller's previous document is still intact on any failure.
    return true;
}

bool read(const QString &path, Document *out, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return fail(error,file.errorString());
    if (file.size() > MaxBytes) return fail(error,"Project exceeds the 16 MiB limit.");
    const QByteArray bytes=file.read(MaxBytes+1);
    if (file.error()!=QFileDevice::NoError) return fail(error,file.errorString());
    return decode(bytes,path,out,error);
}
bool write(const QString &path, const Document &doc, QString *error)
{
    if (error) error->clear();
    std::string reason;
    if (!validate(doc,&reason)) return fail(error,q(reason));
    if (!doc.effectsJson.empty()) {
        QJsonParseError parse;
        const auto effects=QJsonDocument::fromJson(QByteArray::fromStdString(doc.effectsJson),&parse);
        if (parse.error!=QJsonParseError::NoError || !effects.isObject())
            return fail(error,"Invalid effect configuration.");
        if (!WfsEffects::validate(effects.object(),error)) return false;
    }
    for(const auto &t:doc.timeline.tracks)for(const auto &c:t.clips)if(!c.effectType.empty()){
        QJsonParseError parse;const auto state=QJsonDocument::fromJson(QByteArray::fromStdString(c.effectJson),&parse);
        if(parse.error!=QJsonParseError::NoError || !state.isObject())return fail(error,"Invalid effect clip JSON.");
        if(!WfsEffects::validate(state.object(),error))return false;
    }
    for(const auto &t:doc.timeline.tracks)for(const auto &c:t.clips)
        if(!WfsEffects::validateAnimation(c.effectType.empty()?QStringLiteral("Video"):q(c.effectType),c.animation))
            return fail(error,"Invalid animation data.");
    const QString target=identity(path);
    const auto collision=[&](const std::string &p){ return !p.empty() && identity(q(p))==target; };
    if (collision(doc.previewPath)) return fail(error,"A project cannot overwrite its media source.");
    for (const auto &m : doc.media) if (collision(m.path)) return fail(error,"A project cannot overwrite a Media asset.");
    for (const auto &t : doc.timeline.tracks) for (const auto &c : t.clips)
        if (collision(c.path)) return fail(error,"A project cannot overwrite a clip's source file.");
    const QByteArray bytes=encode(doc,path);
    if (bytes.size()>MaxBytes) return fail(error,"Project exceeds the 16 MiB limit.");
    QSaveFile file(path);
    file.setDirectWriteFallback(false); // Never truncate the previous valid project on failure.
    if (!file.open(QIODevice::WriteOnly)) return fail(error,file.errorString());
    if (file.write(bytes)!=bytes.size()) { file.cancelWriting(); return fail(error,file.errorString()); }
    if (!file.commit()) return fail(error,file.errorString());
    return true;
}
QStringList missingSources(const Document &doc)
{
    QSet<QString> paths;
    const auto add=[&](const std::string &p){ if (!p.empty() && !QFileInfo(q(p)).isFile()) paths.insert(q(p)); };
    for (const auto &m : doc.media) add(m.path);
    for (const auto &t : doc.timeline.tracks) for (const auto &c : t.clips) add(c.path);
    add(doc.previewPath);
    QStringList result=paths.values(); result.sort(); return result;
}
bool relinkMissingSource(Document &doc, const QString &oldPath, const QString &newPath, QString *error)
{
    if (error) error->clear();
    if (oldPath.isEmpty() || QFileInfo(oldPath).isFile())
        return fail(error,"Only a missing source can be relinked.");
    if (newPath.isEmpty() || !QDir::isAbsolutePath(newPath) || !QFileInfo(newPath).isFile())
        return fail(error,"Select an existing local media file.");
    const QString replacement = absolute(newPath);
    if (replacement.endsWith(QStringLiteral(".wfsproject"), Qt::CaseInsensitive))
        return fail(error,"A project file cannot be used as a media source.");
    QFile source(replacement);
    if (!source.open(QIODevice::ReadOnly))
        return fail(error,"Cannot read the selected source: " + source.errorString());
    source.close();

    const std::string oldValue = s(oldPath), newValue = s(replacement);
    const QString target = identity(replacement);
    QSet<QString> otherPaths;
    bool found = false;
    const auto inspect = [&](const std::string &p) {
        if (p == oldValue) found = true;
        else if (!p.empty()) otherPaths.insert(q(p));
    };
    for (const auto &m : doc.media) inspect(m.path);
    for (const auto &t : doc.timeline.tracks)
        for (const auto &c : t.clips) inspect(c.path);
    inspect(doc.previewPath);
    if (!found) return fail(error,"The missing source is no longer referenced by this project.");
    for (const QString &p : otherPaths)
        if (identity(p) == target)
            return fail(error,"That file is already referenced as a different source in this project.");

    Document candidate = doc;
    const auto replacePath = [&](std::string &p) { if (p == oldValue) p = newValue; };
    for (auto &m : candidate.media) replacePath(m.path);
    for (auto &t : candidate.timeline.tracks)
        for (auto &c : t.clips) replacePath(c.path);
    replacePath(candidate.previewPath);
    std::string reason;
    if (!validate(candidate,&reason)) return fail(error,q(reason));
    doc = std::move(candidate);
    return true;
}

QByteArray contentFingerprint(Document doc)
{
    doc.timeline.playhead=0; doc.timeline.selectedId=0; doc.timeline.zoom=48;
    doc.timeline.scrollX=doc.timeline.scrollY=0; doc.previewPath.clear(); doc.previewPosition=0;
    return QCryptographicHash::hash(encode(doc,QDir::root().filePath("state.wfsproject")),QCryptographicHash::Sha256);
}
} // namespace WfsProject
