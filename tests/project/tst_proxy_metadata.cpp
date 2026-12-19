#include "timelineproxymetadatapolicy.h"
#include <QTest>

namespace {
// Frozen pre-OPT-4.2b decision for regression comparison. The new policy
// may explain rejection differently; legacy fixtures must retain decisions.
// Verified 180 and quarter-turn cases are tested separately as intentional extensions.
qint64 legacyInspect(const QByteArray &json,bool &checkSourceSar)
{
    checkSourceSar=false;
    QJsonParseError err;
    const auto doc=QJsonDocument::fromJson(json,&err);
    if(err.error!=QJsonParseError::NoError || !doc.isObject())return -1;
    const auto root=doc.object();
    bool formatOk=false;
    const auto formatStart=root.value("format").toObject().value("start_time").toString().toDouble(&formatOk);
    if(!formatOk || !std::isfinite(formatStart) || formatStart!=0.0)return -1;
    QJsonObject video;
    int videos=0;
    for(const auto &value:root.value("streams").toArray()){
        const auto stream=value.toObject();
        if(stream.value("codec_type").toString()=="video"){video=stream;++videos;}
    }
    const auto sarValue=video.value("sample_aspect_ratio");
    if(!sarValue.isUndefined() && !sarValue.isString())return -1;
    const auto sarText=sarValue.toString().toUtf8();
    const auto sar=WfsProxySar::metadata(
        std::string_view(sarText.constData(),std::size_t(sarText.size())));
    if(videos!=1 || video.value("disposition").toObject().value("attached_pic").toInt()!=0 ||
       sar==WfsProxySar::Metadata::Unsupported ||
       video.value("width").toInt()<2 || video.value("height").toInt()<2)return -1;
    const auto pix=video.value("pix_fmt").toString();
    if(pix!="yuv420p" && pix!="yuvj420p" && pix!="nv12" &&
       pix!="yuv422p" && pix!="yuvj422p" && pix!="yuv444p" && pix!="yuvj444p")return -1;
    const auto order=video.value("field_order").toString();
    if(!order.isEmpty() && order!="unknown" && order!="progressive")return -1;
    const auto transfer=video.value("color_transfer").toString();
    const auto space=video.value("color_space").toString();
    const auto primaries=video.value("color_primaries").toString();
    if(transfer=="smpte2084" || transfer=="arib-std-b67" ||
       primaries=="bt2020" || (!space.isEmpty() && space!="unknown" &&
       space!="unspecified" && space!="bt709" && space!="smpte170m" && space!="bt470bg"))return -1;
    if(video.value("tags").toObject().contains("rotate"))return -1;
    for(const auto &value:video.value("side_data_list").toArray()){
        const auto side=value.toObject();
        if(side.contains("rotation") || side.value("side_data_type").toString().contains("Display Matrix",Qt::CaseInsensitive))return -1;
    }
    bool startOk=false,durationOk=false;
    const auto start=video.value("start_time").toString().toDouble(&startOk);
    const auto duration=video.value("duration").toString().toDouble(&durationOk);
    if(!startOk || start!=0.0 || !durationOk || !std::isfinite(duration) ||
       duration<=0.0 || duration>double(WfsProxy::maxDurationUs)/1000000.0)return -1;
    checkSourceSar=sar==WfsProxySar::Metadata::Unspecified;
    return qint64(std::llround(duration*1000000.0));
}

QJsonObject validVideo(){
    return {{"index",0},{"codec_type","video"},{"codec_name","hevc"},
        {"sample_aspect_ratio","1:1"},{"width",1920},{"height",1080},
        {"pix_fmt","yuv420p"},{"field_order","progressive"},
        {"color_transfer","bt709"},{"color_space","bt709"},{"color_primaries","bt709"},
        {"start_time","0.000000"},{"duration","10.123456"},
        {"time_base","1/600"},{"avg_frame_rate","30000/1001"},
        {"r_frame_rate","30000/1001"}};
}
QJsonObject validFormat(){
    return {{"start_time","0.000000"},{"duration","10.123456"}};
}
QByteArray json(const QJsonObject &video,const QJsonObject &format=validFormat()){
    return QJsonDocument(QJsonObject{{"format",format},
        {"streams",QJsonArray{video}}}).toJson(QJsonDocument::Compact);
}
}

class ProxyMetadataTest final:public QObject {
    Q_OBJECT
private slots:
    void decisions_data(){
        QTest::addColumn<QByteArray>("metadata");
        QTest::addColumn<QString>("expectedReason");
        const auto add=[](const char *name,const QByteArray &metadata,const char *reason){
            QTest::newRow(name)<<metadata<<QString::fromLatin1(reason);
        };
        const auto field=[&](const char *name,const char *key,const QJsonValue &value,const char *reason){
            auto v=validVideo();
            v.insert(QString::fromLatin1(key),value);
            add(name,json(v),reason);
        };
        add("valid",json(validVideo()),"eligible");
        add("invalid-json","not json","metadata-invalid-json");
        add("non-object","[]","metadata-invalid-json");
        auto f=validFormat();f.remove("start_time");
        add("format-missing",json(validVideo(),f),"metadata-format-start-invalid");
        f=validFormat();f.insert("start_time",0);
        add("format-numeric",json(validVideo(),f),"metadata-format-start-invalid");
        f.insert("start_time","0.001000");
        add("format-nonzero",json(validVideo(),f),"metadata-format-start-nonzero");
        f.insert("start_time","-0.000000");
        add("format-negative-zero",json(validVideo(),f),"eligible");
        add("no-video",QJsonDocument(QJsonObject{{"format",validFormat()},
            {"streams",QJsonArray{}}}).toJson(),"metadata-video-count");
        add("multiple-video",QJsonDocument(QJsonObject{{"format",validFormat()},
            {"streams",QJsonArray{validVideo(),validVideo()}}}).toJson(),"metadata-video-count");
        field("attached-picture","disposition",QJsonObject{{"attached_pic",1}},"metadata-attached-picture");
        field("sar-type","sample_aspect_ratio",1,"metadata-sar-type");
        field("sar-nonsquare","sample_aspect_ratio","4:3","metadata-sar-unsupported");
        field("sar-unspecified","sample_aspect_ratio","N/A","eligible");
        field("sar-zero","sample_aspect_ratio","0:1","eligible");
        field("sar-empty","sample_aspect_ratio","","eligible");
        auto v=validVideo();v.remove("sample_aspect_ratio");
        add("sar-missing",json(v),"eligible");
        field("width","width",1,"metadata-dimensions");
        field("height","height",0,"metadata-dimensions");
        for(const char *pix:{"yuv420p","yuvj420p","nv12","yuv422p","yuvj422p","yuv444p","yuvj444p"})
            field(pix,"pix_fmt",pix,"eligible");
        field("ten-bit","pix_fmt","yuv420p10le","metadata-pixel-format");
        field("field-order","field_order","tt","metadata-field-order");
        field("field-unknown","field_order","unknown","eligible");
        field("field-empty","field_order","","eligible");
        field("hdr-pq","color_transfer","smpte2084","metadata-hdr-transfer");
        field("hdr-hlg","color_transfer","arib-std-b67","metadata-hdr-transfer");
        field("wide-primaries","color_primaries","bt2020","metadata-bt2020-primaries");
        field("wide-space","color_space","bt2020nc","metadata-color-space");
        field("unknown-space","color_space","unspecified","eligible");
        field("601-space","color_space","smpte170m","eligible");
        field("rotate-zero-tag","tags",QJsonObject{{"rotate","0"}},"metadata-rotation-tag");
        field("rotate-zero-side","side_data_list",QJsonArray{QJsonObject{{"rotation",0}}},
              "metadata-rotation-side-data");
        field("display-matrix","side_data_list",QJsonArray{QJsonObject{{"side_data_type","Display Matrix"}}},
              "metadata-display-matrix");
        field("start-invalid","start_time","N/A","metadata-stream-start-invalid");
        field("start-number","start_time",0,"metadata-stream-start-invalid");
        field("start-positive","start_time","0.066667","metadata-stream-start-nonzero");
        field("start-negative","start_time","-0.033333","metadata-stream-start-nonzero");
        field("start-negative-zero","start_time","-0.000000","eligible");
        field("duration-invalid","duration","N/A","metadata-duration-invalid");
        field("duration-zero","duration","0","metadata-duration-invalid");
        field("duration-negative","duration","-1","metadata-duration-invalid");
        field("duration-rounded-zero","duration","0.0000001","metadata-duration-rounds-zero");
        field("duration-limit","duration","3600.000001","metadata-duration-limit");
        field("duration-max","duration","3600","eligible");
        v=validVideo();v.remove("duration");
        add("duration-missing",json(v),"metadata-duration-invalid");
    }
    void decisions(){
        QFETCH(QByteArray,metadata);
        QFETCH(QString,expectedReason);
        bool oldSar=false;
        const auto oldDuration=legacyInspect(metadata,oldSar);
        const auto result=WfsProxyMetadata::inspect(metadata);
        QCOMPARE(result.reason,expectedReason);
        QCOMPARE(result.eligible(),oldDuration>0);
        QCOMPARE(result.eligible(),expectedReason==QStringLiteral("eligible"));
        if(result.eligible()){
            QCOMPARE(result.durationUs,oldDuration);
            QCOMPARE(result.verifySourceSar,oldSar);
        }
    }
    void attachedPictureSelection(){
        auto video=validVideo();video.insert("index",5);
        QJsonObject cover{{"index",2},{"codec_type","video"},{"codec_name","mjpeg"},
            {"disposition",QJsonObject{{"attached_pic",1}}}};
        QJsonObject audio{{"index",0},{"codec_type","audio"}};
        const auto inspect=[](const QJsonArray &streams){
            return WfsProxyMetadata::inspect(QJsonDocument(QJsonObject{{"format",validFormat()},
                {"streams",streams}}).toJson(QJsonDocument::Compact));
        };
        for(const auto &streams:{QJsonArray{audio,cover,video},QJsonArray{audio,video,cover}}){
            const auto result=inspect(streams);
            QVERIFY(result.eligible());QCOMPARE(result.streamIndex,5);
            QCOMPARE(result.durationUs,qint64(10123456));
            QCOMPARE(result.evidence.value("attachedPictureStreams").toInt(),1);
            QCOMPARE(result.evidence.value("movingVideoStreams").toInt(),1);
            QCOMPARE(result.evidence.value("codec").toString(),QStringLiteral("hevc"));
        }
        auto second=video;second.insert("index",7);
        QCOMPARE(inspect(QJsonArray{video,cover,second}).reason,QStringLiteral("metadata-video-count"));
        QCOMPARE(inspect(QJsonArray{cover}).reason,QStringLiteral("metadata-attached-picture"));
        auto duplicate=audio;duplicate.insert("index",5);
        QVERIFY(!inspect(QJsonArray{video,duplicate,cover}).eligible());
        auto invalid=video;invalid.remove("index");
        QVERIFY(!inspect(QJsonArray{invalid,cover}).eligible());
        invalid=video;invalid.insert("start_time","0.001000");
        QCOMPARE(inspect(QJsonArray{cover,invalid}).reason,QStringLiteral("metadata-stream-start-nonzero"));
        invalid=video;invalid.insert("sample_aspect_ratio","4:3");
        QCOMPARE(inspect(QJsonArray{cover,invalid}).reason,QStringLiteral("metadata-sar-unsupported"));
        invalid=video;invalid.insert("color_transfer","smpte2084");
        QCOMPARE(inspect(QJsonArray{cover,invalid}).reason,QStringLiteral("metadata-hdr-transfer"));
    }
    void pure180Only(){
        const QString origin=QStringLiteral("\n00000000: -65536 0 0\n00000001: 0 -65536 0\n00000002: 0 0 1073741824\n");
        const QString translated=QStringLiteral("00000000: -65536 0 0\n00000001: 0 -65536 0\n00000002: 125829120 70778880 1073741824\n");
        QJsonObject side{{"side_data_type","Display Matrix"},{"rotation",-180},{"displaymatrix",origin}};
        auto v=validVideo();v.remove("sample_aspect_ratio");
        v.insert("side_data_list",QJsonArray{side});
        auto result=WfsProxyMetadata::inspect(json(v));
        QVERIFY(result.eligible());QVERIFY(result.rotate180);QVERIFY(result.verifySourceSar);
        QCOMPARE(result.durationUs,qint64(10123456));
        QCOMPARE(result.evidence.value("matrixCoefficients").toArray().size(),9);
        side.insert("rotation",180);side.insert("displaymatrix",translated);
        v.insert("side_data_list",QJsonArray{side});
        result=WfsProxyMetadata::inspect(json(v));
        QVERIFY(result.eligible());QVERIFY(result.rotate180);
        v.insert("start_time","0.001000");
        result=WfsProxyMetadata::inspect(json(v));
        QVERIFY(!result.eligible());QVERIFY(!result.rotate180);
        QCOMPARE(result.reason,QStringLiteral("metadata-stream-start-nonzero"));
        v.insert("start_time","0.000000");v.insert("sample_aspect_ratio","4:3");
        QCOMPARE(WfsProxyMetadata::inspect(json(v)).reason,QStringLiteral("metadata-sar-unsupported"));
        v.remove("sample_aspect_ratio");
        v.insert("side_data_list",QJsonArray{side,side});
        QVERIFY(!WfsProxyMetadata::inspect(json(v)).eligible());
        for(const auto &angle:QJsonArray{90,0,"180",QJsonValue(QJsonValue::Null)}){
            auto invalid=side;invalid.insert("rotation",angle);
            v.insert("side_data_list",QJsonArray{invalid});
            QVERIFY(!WfsProxyMetadata::inspect(json(v)).eligible());
        }
        side.remove("displaymatrix");v.insert("side_data_list",QJsonArray{side});
        QVERIFY(!WfsProxyMetadata::inspect(json(v)).eligible());
        side.insert("displaymatrix",origin);v.insert("side_data_list",QJsonArray{side});
        v.insert("tags",QJsonObject{{"rotate","180"}});
        QCOMPARE(WfsProxyMetadata::inspect(json(v)).reason,QStringLiteral("metadata-rotation-tag"));
        v.remove("tags");v.remove("side_data_list");
        result=WfsProxyMetadata::inspect(json(v));
        QVERIFY(result.eligible());QVERIFY(!result.rotate180);
    }
    void quarterTurns(){
        const QString clockwise=QStringLiteral("\n00000000: 0 65536 0\n00000001: -65536 0 0\n00000002: 0 0 1073741824\n");
        const QString counter=QStringLiteral("00000000: 0 -65536 0\n00000001: 65536 0 0\n00000002: 0 0 1073741824\n");
        auto v=validVideo();v.insert("width",1280);v.insert("height",720);
        v.remove("sample_aspect_ratio");
        for(int angle:{-90,90}){
            QJsonObject side{{"side_data_type","Display Matrix"},{"rotation",angle},
                {"displaymatrix",angle==-90?clockwise:counter}};
            const auto inspect=[&](const QJsonObject &item){
                auto input=v;input.insert("side_data_list",QJsonArray{item});
                return WfsProxyMetadata::inspect(json(input));
            };
            auto result=inspect(side);
            QVERIFY(result.eligible());QCOMPARE(result.rotationDegrees,angle);
            QVERIFY(!result.rotate180);QVERIFY(result.verifySourceSar);
            QCOMPARE(result.streamIndex,0);QCOMPARE(result.durationUs,qint64(10123456));
            QCOMPARE(result.evidence.value("matrixQuarterTurn").toInt(),angle);
            side.insert("displaymatrix",angle==-90?
                QStringLiteral("00000000: 0 65536 0\n00000001: -65536 0 0\n00000002: 47185920 0 1073741824\n"):
                QStringLiteral("00000000: 0 -65536 0\n00000001: 65536 0 0\n00000002: 0 83886080 1073741824\n"));
            result=inspect(side);QVERIFY(result.eligible());QCOMPARE(result.rotationDegrees,angle);
            auto invalid=side;invalid.insert("rotation",-angle);
            QVERIFY(!inspect(invalid).eligible());QCOMPARE(inspect(invalid).rotationDegrees,0);
            invalid=side;invalid.insert("rotation",QString::number(angle));
            QVERIFY(!inspect(invalid).eligible());
            invalid=side;invalid.remove("displaymatrix");QVERIFY(!inspect(invalid).eligible());
            auto input=v;input.insert("side_data_list",QJsonArray{side,side});
            QVERIFY(!WfsProxyMetadata::inspect(json(input)).eligible());
            input=v;input.insert("side_data_list",QJsonArray{side});
            input.insert("sample_aspect_ratio","4:3");
            QCOMPARE(WfsProxyMetadata::inspect(json(input)).reason,QStringLiteral("metadata-sar-unsupported"));
            input.remove("sample_aspect_ratio");input.insert("start_time","0.001000");
            result=WfsProxyMetadata::inspect(json(input));
            QVERIFY(!result.eligible());QCOMPARE(result.rotationDegrees,0);
            input.insert("start_time","0.000000");input.insert("tags",QJsonObject{{"rotate",QString::number(angle)}});
            QCOMPARE(WfsProxyMetadata::inspect(json(input)).reason,QStringLiteral("metadata-rotation-tag"));
        }
    }
    void evidenceIsAllowlisted(){
        auto v=validVideo();
        v.insert("tags",QJsonObject{{"location","PRIVATE_LOCATION"},{"rotate","PRIVATE_PATH"}});
        v.insert("codec_name","C:/PRIVATE_PATH/file.mov");
        v.insert("sample_aspect_ratio","PRIVATE_SAR");
        auto f=validFormat();
        f.insert("filename","PRIVATE_FILENAME");
        f.insert("tags",QJsonObject{{"comment","PRIVATE_COMMENT"}});
        const auto result=WfsProxyMetadata::inspect(json(v,f));
        const auto evidence=QJsonDocument(result.evidence).toJson(QJsonDocument::Compact);
        QVERIFY(!evidence.contains("PRIVATE_"));
        QCOMPARE(result.evidence.value("codec").toString(),QStringLiteral("<redacted>"));
        QCOMPARE(result.evidence.value("sar").toString(),QStringLiteral("<redacted>"));
        QCOMPARE(result.evidence.value("streamStart").toString(),QStringLiteral("0.000000"));
        QCOMPARE(result.evidence.value("timeBase").toString(),QStringLiteral("1/600"));
        QVERIFY(result.evidence.value("rotationTagPresent").toBool());
        QCOMPARE(result.evidence.value("rotationTag").toString(),QStringLiteral("<redacted>"));
        QCOMPARE(WfsProxyMetadata::safeToken(QString(65,QChar('a')),WfsProxyMetadata::Token::Identifier),
                 QStringLiteral("<redacted>"));
    }
};
QTEST_GUILESS_MAIN(ProxyMetadataTest)
#include "tst_proxy_metadata.moc"
