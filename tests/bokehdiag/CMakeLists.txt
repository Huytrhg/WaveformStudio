cmake_minimum_required(VERSION 3.19)
project(WfsBokehDiagnostics LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# The isolated CPU-dispatch probe uses this exact Qt version's private API.
# Neither the application nor the project regression suite links this target.
find_package(Qt6 6.8.3 EXACT REQUIRED COMPONENTS Core Gui)
add_executable(bokeh_diagnostics bokeh_diagnostics.cpp dispatch_probe.cpp)
set_source_files_properties(bokeh_diagnostics.cpp PROPERTIES
    COMPILE_DEFINITIONS "main=wfsBokehDiagnosticMain")
target_include_directories(bokeh_diagnostics PRIVATE ../..)
target_link_libraries(bokeh_diagnostics PRIVATE Qt6::Core Qt6::CorePrivate Qt6::Gui)
enable_testing()
add_test(NAME bokeh_reference_repeatability COMMAND bokeh_diagnostics)
set_tests_properties(bokeh_reference_repeatability PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)
