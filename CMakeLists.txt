cmake_minimum_required(VERSION 3.19)

project(WaveformStudio VERSION 0.1 LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Widgets
    Multimedia
    MultimediaWidgets
    Concurrent
    Network
)

qt_standard_project_setup()

qt_add_executable(WaveformStudio
    WIN32 MACOSX_BUNDLE

    main.cpp
    mainwindow.cpp
    mainwindow.h
    projectcontroller.cpp
    projectcontroller.h
    projectdocument.cpp
    projectdocument.h
    projectrules.h
    effectprojectstate.h
    timelineproject.cpp
    timelinevideoplan.h
    timelineplayback.cpp
    timelineplayback.h
    timelineboundaryhold.h
    timelineframecache.h
    timelinepreloadpolicy.h
    timelinegappolicy.h
    timelinehandoffpolicy.h
    timelinestandbypolicy.h
    timelinerecoverypolicy.h
    timelineframeboundarypolicy.h
    timelinepreloader.h
    timelinepreloader.cpp
    timelineproxypolicy.h
    timelineproxycoveragepolicy.h
    timelineproxyjobpolicy.h
    timelineproxysarpolicy.h
    timelineproxymetadatapolicy.h
    timelineproxyorientationpolicy.h
    timelineproxybudgetpolicy.h
    timelineproxystore.h
    timelineproxystore.cpp
    timelinewidget.cpp
    timelinewidget.h
    timelineviewpolicy.h
    timelinepaintpolicy.h
    timelinecliprules.h
    timelineripple.h
    timelineaudio.h
    timelineaudio.cpp
    timelineaudiorules.h
    timelinepcmcache.h
    timelineaudiopumppolicy.h
    timelineaudioservicepolicy.h
    timelinewaveform.h
    timelineavclockdiagnostics.h
    timelineclockcompensation.h
    timelineeffectplan.h
    timelineexport.h
    timelineexport.cpp
    timelineexportprocess.h
    timelineexportendurance.h
    timelineexportprofile.h
    timelineexportframes.h
    timelineexportbackground.h
    timelineexportlookahead.h
    timelineexportpolicy.h
    timelineexportcanvasanalysis.h
    timelineexportrules.h
    timelineintervalindex.h
    timelinespectrumfft.h
    timelinespectrumstate.h
    timelinespectrumframes.h
    timelineoverlaystate.h
    timelineoverlayframes.h
    timelinevisualsettings.h
    timelinealignment.h
    effectclipeditor.h
    mediaimportbatch.h
    timelineanimation.h
    animationeditor.h
    animationeditorpolicy.h
    mainwindow.ui
    spectrumanalyzer.cpp
    spectrumanalyzer.h
    spectrumrenderer.h
    spectrumbarsoptimized.h
    spectrumlinespolicy.h
    spectrumlinesresponse.h
    spectrumlinesaudio.h
    spectrumlinespainter.h
    spectrumlinesblur.h
    spectrumglowblur.h
    spectrumshapegeometry.h
    spectrumexportframes.h
    effectoverlays.h
    overlayvisualmath.h
    bokehvisuals.h
    bokehpreparedmotion.h
    bokehpreparedpaint.h
    gpurenderer.cpp
    gpurenderer.h
    nativegpupresenter.cpp
    nativegpupresenter.h
)

target_link_libraries(WaveformStudio
    PRIVATE
        Qt6::Core
        Qt6::Widgets
        Qt6::Multimedia
        Qt6::MultimediaWidgets
        Qt6::Concurrent
        Qt6::Network
)

install(TARGETS WaveformStudio
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET WaveformStudio
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)

install(SCRIPT ${deploy_script})

# Native Direct3D 11 runtime (Windows only).
if(WIN32)
    target_link_libraries(WaveformStudio PRIVATE d3d11 dxgi d3dcompiler psapi)
endif()
