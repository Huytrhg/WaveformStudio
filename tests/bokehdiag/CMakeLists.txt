cmake_minimum_required(VERSION 3.19)
project(WfsBokehDiagnostics LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.8.3 EXACT REQUIRED COMPONENTS Core Gui)
# QtGui chooses its raster function tables in a library constructor, BEFORE
# main. Keep it out of the launcher's link dependencies; load the payload only
# after the isolated CPU-mask intervention has been read back and verified.
add_library(bokeh_diagnostics_payload SHARED bokeh_diagnostics.cpp payload_entry.cpp)
set_source_files_properties(bokeh_diagnostics.cpp PROPERTIES
    COMPILE_DEFINITIONS "main=wfsBokehDiagnosticMain")
target_include_directories(bokeh_diagnostics_payload PRIVATE ../..)
target_link_libraries(bokeh_diagnostics_payload PRIVATE Qt6::Core Qt6::Gui)
add_executable(bokeh_diagnostics dispatch_probe.cpp)
target_link_libraries(bokeh_diagnostics PRIVATE Qt6::Core Qt6::CorePrivate ${CMAKE_DL_LIBS})
add_dependencies(bokeh_diagnostics bokeh_diagnostics_payload)
enable_testing()
add_test(NAME bokeh_reference_repeatability COMMAND bokeh_diagnostics)
set_tests_properties(bokeh_reference_repeatability PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 180)
