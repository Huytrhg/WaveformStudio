#pragma once
#include "../rasterb6/dispatch_check.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QStringList>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#endif

// Read the actual process module paths, not just the SDK configured by CMake.
inline QStringList loadedModules() {
    QSet<QString> modules;
#ifdef Q_OS_WIN
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,GetCurrentProcessId());
    if(snapshot==INVALID_HANDLE_VALUE)return {};
    MODULEENTRY32W e{};e.dwSize=sizeof(e);
    if(Module32FirstW(snapshot,&e)){
        do {modules.insert(QDir::fromNativeSeparators(QString::fromWCharArray(e.szExePath)));} while(Module32NextW(snapshot,&e));
    }
    CloseHandle(snapshot);
#else
    QFile maps("/proc/self/maps");
    if(!maps.open(QIODevice::ReadOnly))return {};
    while(!maps.atEnd()){
        const QByteArray line=maps.readLine();
        const auto i=line.indexOf('/');
        if(i>=0)modules.insert(QString::fromUtf8(line.mid(i).trimmed()));
    }
#endif
    auto list=modules.values();list.sort();return list;
}

inline bool verifyRuntime(const QString &prefix,bool media) {
    const QString root=QFileInfo(prefix).canonicalFilePath();
    if(root.isEmpty()||!normalAvx2())return false;
    bool core=false,gui=false,widgets=false,multimedia=false,plugin=false;
    bool avcodec=false,avformat=false,avutil=false,swscale=false,swresample=false;
    const auto modules=loadedModules();
    for(const auto &path:modules){
        const auto name=QFileInfo(path).fileName().toLower();
        const bool qt=name.startsWith("qt6")||name.startsWith("libqt6");
        const bool ffplugin=name.contains("ffmpegmediaplugin");
        if(qt||ffplugin){
            const auto actual=QFileInfo(path).canonicalFilePath();
#ifdef Q_OS_WIN
            const bool inRoot=actual.startsWith(root+"/",Qt::CaseInsensitive);
#else
            const bool inRoot=actual.startsWith(root+"/");
#endif
            std::cout<<"WFS-B6B module "<<actual.toStdString()<<std::endl;
            if(!inRoot)return false;
        }
        core|=name.startsWith("qt6core.")||name.startsWith("libqt6core.");
        gui|=name.startsWith("qt6gui.")||name.startsWith("libqt6gui.");
        widgets|=name.startsWith("qt6widgets.")||name.startsWith("libqt6widgets.");
        multimedia|=name.startsWith("qt6multimedia.")||name.startsWith("libqt6multimedia.");
        plugin|=ffplugin;
        avcodec|=name.startsWith("avcodec-")||name.startsWith("libavcodec.");
        avformat|=name.startsWith("avformat-")||name.startsWith("libavformat.");
        avutil|=name.startsWith("avutil-")||name.startsWith("libavutil.");
        swscale|=name.startsWith("swscale-")||name.startsWith("libswscale.");
        swresample|=name.startsWith("swresample-")||name.startsWith("libswresample.");
    }
    const bool pass=core&&gui&&widgets&&(!media||(multimedia&&plugin&&avcodec&&avformat&&avutil&&swscale&&swresample));
    std::cout<<"WFS-B6B runtime-identity="<<pass<<" media="<<media<<std::endl;
    return pass;
}
