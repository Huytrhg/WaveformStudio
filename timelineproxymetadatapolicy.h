#ifndef WFS_TIMELINE_PROXY_METADATA_POLICY_H
#define WFS_TIMELINE_PROXY_METADATA_POLICY_H

#include "timelineproxypolicy.h"
#include "timelineproxycoveragepolicy.h"
#include "timelineproxysarpolicy.h"
#include "timelineproxyorientationpolicy.h"
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <cmath>

// OPT-5.3 Final-P1: verified pure quarter turns and legacy 180-degree orientation.
// Evidence is a bounded allowlist, never raw probe JSON,
// filename, tags, creation date, location or FFmpeg stderr.
namespace WfsProxyMetadata {
struct Inspection {
    qint64 durationUs=-1;
    int streamIndex=-1;
    bool verifySourceSar=false;
    bool rotate180=false; // Retained for existing diagnostics/tests.
    int rotationDegrees=0; // Signed FFprobe angle; +/-180 normalized to 180.
    QString reason=QStringLiteral("metadata-invalid-json");
    QJsonObject evidence;
    bool eligible() const {return durationUs>0;}
};
enum class Token { Identifier, Number, Ratio };
inline QString safeToken(const QJsonValue &value,Token kind)
{
    if(value.isUndefined())return QStringLiteral("<missing>");
    if(!value.isString())return QStringLiteral("<non-string>");
    const auto s=value.toString();
    if(s.isEmpty())return QStringLiteral("<empty>");
    if(s.size()>64)return QStringLiteral("<redacted>");
    if(kind!=Token::Identifier &&
       (s=="N/A" || s=="nan" || s=="inf" || s=="-inf" || s=="+inf"))return s;
    for(const QChar c:s){
        const auto u=c.unicode();
        const bool digit=u>='0' && u<='9';
        const bool alpha=(u>='A' && u<='Z') || (u>='a' && u<='z');
        bool allowed=digit;
        if(kind==Token::Identifier)allowed=allowed || alpha || u=='_' || u=='-';
        else if(kind==Token::Number)allowed=allowed || u=='+' || u=='-' ||
            u=='.' || u=='e' || u=='E';
        else allowed=allowed || u==':' || u=='/' || u=='+' || u=='-';
        if(!allowed)return QStringLiteral("<redacted>");
    }
    return s;
}
inline Inspection inspect(const QByteArray &json)
{
    Inspection result;
    QJsonParseError err;
    const auto doc=QJsonDocument::fromJson(json,&err);
    if(err.error!=QJsonParseError::NoError || !doc.isObject())return result;
    const auto root=doc.object();
    const auto format=root.value("format").toObject();
    QJsonObject video;
    std::vector<QJsonObject> videoObjects;
    std::vector<WfsProxyCoverage::VideoStream> streams;
    for(const auto &value:root.value("streams").toArray()){
        const auto stream=value.toObject();
        if(stream.value("codec_type").toString()!="video")continue;
        const auto disposition=stream.value("disposition");
        const auto attached=disposition.toObject().value("attached_pic");
        const int flag=disposition.isUndefined()||disposition.isObject()?
            (attached.isUndefined()?0:attached.toInt(-1)):-1;
        streams.push_back({stream.value("index").toInt(-1),flag});
        videoObjects.push_back(stream);
    }
    const auto selected=WfsProxyCoverage::select(streams);
    using WfsProxyCoverage::Selection;
    if(selected.state==Selection::Selected)video=videoObjects[selected.ordinal];
    else if(!videoObjects.empty())video=videoObjects.back(); // rejection evidence only
    const int videos=int(streams.size());
    const auto tags=video.value("tags").toObject();
    const bool rotateTag=tags.contains("rotate");
    bool rotationSide=false,displayMatrix=false;
    QJsonValue rotationValue(QJsonValue::Undefined);
    QJsonObject matrixSide;
    int rotationCount=0,matrixCount=0;
    for(const auto &value:video.value("side_data_list").toArray()){
        const auto side=value.toObject();
        if(side.contains("rotation")){
            rotationSide=true;rotationValue=side.value("rotation");++rotationCount;
        }
        if(side.value("side_data_type").toString().contains("Display Matrix",Qt::CaseInsensitive)){
            displayMatrix=true;matrixSide=side;++matrixCount;
        }
    }
    using T=Token;
    const auto sarValue=video.value("sample_aspect_ratio");
    result.evidence={
        {"videoStreams",videos},{"movingVideoStreams",selected.moving},
        {"attachedPictureStreams",selected.attached},{"selectedStreamIndex",selected.index},
        {"formatStart",safeToken(format.value("start_time"),T::Number)},
        {"formatDuration",safeToken(format.value("duration"),T::Number)},
        {"streamStart",safeToken(video.value("start_time"),T::Number)},
        {"streamDuration",safeToken(video.value("duration"),T::Number)},
        {"timeBase",safeToken(video.value("time_base"),T::Ratio)},
        {"averageFrameRate",safeToken(video.value("avg_frame_rate"),T::Ratio)},
        {"realFrameRate",safeToken(video.value("r_frame_rate"),T::Ratio)},
        {"codec",safeToken(video.value("codec_name"),T::Identifier)},
        {"sar",safeToken(sarValue,T::Ratio)},
        {"attachedPic",video.value("disposition").toObject().value("attached_pic").toInt()},
        {"width",video.value("width").toInt()},{"height",video.value("height").toInt()},
        {"pixelFormat",safeToken(video.value("pix_fmt"),T::Identifier)},
        {"fieldOrder",safeToken(video.value("field_order"),T::Identifier)},
        {"transfer",safeToken(video.value("color_transfer"),T::Identifier)},
        {"colorSpace",safeToken(video.value("color_space"),T::Identifier)},
        {"primaries",safeToken(video.value("color_primaries"),T::Identifier)},
        {"rotationTagPresent",rotateTag},{"rotationSideDataPresent",rotationSide},
        {"displayMatrixPresent",displayMatrix}};
    if(rotateTag)result.evidence.insert("rotationTag",safeToken(tags.value("rotate"),T::Number));
    if(rotationSide){
        if(rotationValue.isDouble() && std::isfinite(rotationValue.toDouble()))
            result.evidence.insert("rotationSideData",rotationValue);
        else result.evidence.insert("rotationSideData",safeToken(rotationValue,T::Number));
    }
    // Inspect the complete matrix, not just ffprobe's derived angle.
    WfsProxyOrientation::Matrix matrix{};
    const auto matrixValue=matrixSide.value("displaymatrix");
    const auto matrixText=matrixValue.isString() && matrixValue.toString().size()<=512?
        matrixValue.toString().toLatin1():QByteArray();
    const bool matrixParsed=matrixCount==1 && WfsProxyOrientation::parse(
        std::string_view(matrixText.constData(),std::size_t(matrixText.size())),matrix);
    const int width=video.value("width").toInt(),height=video.value("height").toInt();
    const bool exact180=matrixParsed && WfsProxyOrientation::pure180(matrix,width,height);
    const int exactQuarter=matrixParsed?WfsProxyOrientation::quarterTurn(matrix,width,height):0;
    result.evidence.insert("displayMatrixCount",matrixCount);
    result.evidence.insert("rotationSideDataCount",rotationCount);
    result.evidence.insert("matrixParsed",matrixParsed);
    if(matrixParsed){
        QJsonArray coefficients;
        for(const auto value:matrix)coefficients.append(int(value));
        result.evidence.insert("matrixCoefficients",coefficients);
    }
    result.evidence.insert("matrixPure180",exact180);
    result.evidence.insert("matrixQuarterTurn",exactQuarter);
    const auto reject=[&](const char *reason){
        result.reason=QString::fromLatin1(reason);return result;
    };

    // Preserve the previous accept/reject predicates, including string
    // parsing, zero-based timing, exact SAR policy and duration limit.
    bool formatOk=false;
    const auto formatStart=format.value("start_time").toString().toDouble(&formatOk);
    if(!formatOk || !std::isfinite(formatStart))return reject("metadata-format-start-invalid");
    if(formatStart!=0.0)return reject("metadata-format-start-nonzero");
    if(!sarValue.isUndefined() && !sarValue.isString())return reject("metadata-sar-type");
    const auto sarText=sarValue.toString().toUtf8();
    const auto sar=WfsProxySar::metadata(
        std::string_view(sarText.constData(),std::size_t(sarText.size())));
    if(selected.state==Selection::Missing||selected.state==Selection::Ambiguous)
        return reject("metadata-video-count");
    if(selected.state==Selection::AttachedOnly)return reject("metadata-attached-picture");
    if(selected.state!=Selection::Selected)return reject("metadata-stream-selection-invalid");
    // Absolute index must identify exactly one input stream (not just video).
    int matching=0;
    for(const auto &value:root.value("streams").toArray())
        if(value.toObject().value("index").toInt(-1)==selected.index)++matching;
    if(matching!=1)return reject("metadata-stream-index-ambiguous");
    if(sar==WfsProxySar::Metadata::Unsupported)return reject("metadata-sar-unsupported");
    if(video.value("width").toInt()<2 || video.value("height").toInt()<2)
        return reject("metadata-dimensions");
    const auto pix=video.value("pix_fmt").toString();
    if(pix!="yuv420p" && pix!="yuvj420p" && pix!="nv12" &&
       pix!="yuv422p" && pix!="yuvj422p" && pix!="yuv444p" && pix!="yuvj444p")
        return reject("metadata-pixel-format");
    const auto order=video.value("field_order").toString();
    if(!order.isEmpty() && order!="unknown" && order!="progressive")
        return reject("metadata-field-order");
    const auto transfer=video.value("color_transfer").toString();
    const auto space=video.value("color_space").toString();
    const auto primaries=video.value("color_primaries").toString();
    if(transfer=="smpte2084" || transfer=="arib-std-b67")return reject("metadata-hdr-transfer");
    if(primaries=="bt2020")return reject("metadata-bt2020-primaries");
    if(!space.isEmpty() && space!="unknown" && space!="unspecified" &&
       space!="bt709" && space!="smpte170m" && space!="bt470bg")return reject("metadata-color-space");
    if(rotateTag)return reject("metadata-rotation-tag");
    // Require exactly one complete Display Matrix with its own numeric
    // angle and matching exact coefficients. No inferred/scalar-only turns.
    int rotationDegrees=0;
    if(rotationSide || displayMatrix){
        const auto angle=matrixSide.value("rotation");
        if(matrixCount!=1 || rotationCount!=1 || !matrixParsed || !angle.isDouble())
            return reject(rotationSide?"metadata-rotation-side-data":"metadata-display-matrix");
        rotationDegrees=WfsProxyOrientation::verifiedRotation(matrix,width,height,angle.toDouble());
        if(!rotationDegrees)return reject("metadata-rotation-side-data");
    }
    bool startOk=false,durationOk=false;
    const auto start=video.value("start_time").toString().toDouble(&startOk);
    const auto duration=video.value("duration").toString().toDouble(&durationOk);
    if(!startOk || !std::isfinite(start))return reject("metadata-stream-start-invalid");
    if(start!=0.0)return reject("metadata-stream-start-nonzero");
    if(!durationOk || !std::isfinite(duration) || duration<=0.0)
        return reject("metadata-duration-invalid");
    if(duration>double(WfsProxy::maxDurationUs)/1000000.0)
        return reject("metadata-duration-limit");
    const auto us=qint64(std::llround(duration*1000000.0));
    if(us<=0)return reject("metadata-duration-rounds-zero");
    result.durationUs=us;
    result.streamIndex=selected.index;
    result.verifySourceSar=sar==WfsProxySar::Metadata::Unspecified;
    result.rotationDegrees=rotationDegrees;
    result.rotate180=rotationDegrees==180;
    result.reason=QStringLiteral("eligible");
    return result;
}
} // namespace WfsProxyMetadata
#endif
