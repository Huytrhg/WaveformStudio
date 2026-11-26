cmake_minimum_required(VERSION 3.19)
project(WaveformStudioClipPropertiesTests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
enable_testing()
add_executable(clip_rules test_clip_rules.cpp)
target_include_directories(clip_rules PRIVATE ../..)
add_test(NAME clip_rules COMMAND clip_rules)
option(BUILD_QT_CLIP_TESTS "Build widget/inspector integration tests" ON)
if(BUILD_QT_CLIP_TESTS)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Test)
    set(CMAKE_AUTOMOC ON)
    add_executable(timeline_clip_properties
        tst_timelineclipproperties.cpp
        ../../timelinewidget.h
        ../../timelinewidget.cpp
        ../../clippropertiespanel.h)
    target_include_directories(timeline_clip_properties PRIVATE ../..)
    target_link_libraries(timeline_clip_properties PRIVATE Qt6::Core Qt6::Widgets Qt6::Test)
    add_test(NAME timeline_clip_properties COMMAND timeline_clip_properties)
    set_tests_properties(timeline_clip_properties PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
