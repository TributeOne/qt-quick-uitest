# Copyright (c) 2026 qt-quick-uitest contributors
# SPDX-License-Identifier: BSD-3-Clause

# A test harness for Qt Quick apps: Qt Quick Test drives the real app
# through ordered scenarios and records a step log, a picture per step (with a
# mark at every click) and a summary. It knows no app: the embedding
# program passes the run's values, the scenarios and the app's window.
#
# The target quickuitest is a static library with the QML module
# QuickUiTest (UiScenario, ScenarioContext, ScenarioRunner, UiTestCase and the C++
# type RunRecorder). An embedding build fetches this repo and declares its
# scenario program with quickuitest_add_scenarios()
# (cmake/QuickUiTestScenarios.cmake), which links the module's plugin and Qt
# Quick Test:
#
#   FetchContent_MakeAvailable(quickuitest)
#   quickuitest_add_scenarios(my_scenarios
#       SOURCES scenarios/tst_scenarios.cpp
#       SCENARIO_DIR scenarios)
#
# and says Q_IMPORT_QML_PLUGIN(QuickUiTestPlugin) in its main file. The
# pure parts (src/quickuitest/names.h, steplog.h, selection.h, config.h,
# clickmarks.h, rundefaults.h) are plain C++ in the namespace QuickUiTest.
# examples/counter (QUICKUITEST_BUILD_EXAMPLES=ON) is a small app with its
# scenario program.
#
# The target quickuitestremote (QUICKUITEST_BUILD_REMOTE=ON) is the receiver
# of a remote controller, for an app's test build: see docs/remote-control.md.
#
# The harness's own tests (QUICKUITEST_BUILD_TESTS=ON) are ctest entries:
# tst_quickuitest (the pure parts) and tst_scenariorunner (the runner on a
# small window of its own, offscreen), and with the receiver tst_remote and
# tst_remote_mcp (the MCP server with the example). Standalone:
#
#   qt-cmake -S . -B build -G Ninja -DQUICKUITEST_BUILD_TESTS=ON
#   cmake --build build && ctest --test-dir build --output-on-failure
cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(QuickUiTest VERSION 0.1 LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

option(QUICKUITEST_BUILD_TESTS "Build the harness's own tests" OFF)
option(QUICKUITEST_BUILD_EXAMPLES "Build the example app and its scenario program" OFF)

option(QUICKUITEST_BUILD_REMOTE "Build the receiver of a remote controller, for test builds" OFF)

set(QUICKUITEST_QT_COMPONENTS Core Gui Qml Quick QuickTest)
if(QUICKUITEST_BUILD_TESTS OR QUICKUITEST_BUILD_REMOTE)
    list(APPEND QUICKUITEST_QT_COMPONENTS Test)
endif()
if(QUICKUITEST_BUILD_REMOTE)
    list(APPEND QUICKUITEST_QT_COMPONENTS Network)
endif()
find_package(Qt6 6.8 REQUIRED COMPONENTS ${QUICKUITEST_QT_COMPONENTS})
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    qt_standard_project_setup(REQUIRES 6.8)
endif()

# Where the module's qmldir and qmltypes go, for qmllint and the QML
# compiler of whoever imports QuickUiTest: <this>/QuickUiTest. An embedding
# build may have set it for all its modules.
if(NOT QT_QML_OUTPUT_DIRECTORY)
    set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/qml)
endif()

# The QML files sit at the module's root (QuickUiTest/UiScenario.qml, not
# QuickUiTest/qml/UiScenario.qml): qmllint reads them from there for a file
# that imports the module, and only at the root, beside the qmldir, do they
# see the module's C++ type RunRecorder.
set(QUICKUITEST_QML_FILES
    qml/UiScenario.qml
    qml/ScenarioContext.qml
    qml/ScenarioRunner.qml
    qml/UiTestCase.qml)
foreach(file IN LISTS QUICKUITEST_QML_FILES)
    get_filename_component(name ${file} NAME)
    set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()

qt_add_library(quickuitest STATIC)
qt_add_qml_module(quickuitest
    URI QuickUiTest
    VERSION 1.0
    QML_FILES ${QUICKUITEST_QML_FILES}
    SOURCES
        src/quickuitest/clickmarks.cpp src/quickuitest/clickmarks.h
        src/quickuitest/config.cpp src/quickuitest/config.h
        src/quickuitest/itemsearch.cpp src/quickuitest/itemsearch.h
        src/quickuitest/runrecorder.cpp src/quickuitest/runrecorder.h
        src/quickuitest/names.cpp src/quickuitest/names.h
        src/quickuitest/runfiles.cpp src/quickuitest/runfiles.h
        src/quickuitest/selection.cpp src/quickuitest/selection.h
        src/quickuitest/rundefaults.h
        src/quickuitest/steplog.cpp src/quickuitest/steplog.h)
# The defaults of a run differ by platform, not by #ifdef.
if(IOS)
    target_sources(quickuitest PRIVATE src/quickuitest/rundefaults_ios.cpp)
else()
    target_sources(quickuitest PRIVATE src/quickuitest/rundefaults.cpp)
endif()
target_include_directories(quickuitest
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src
    # The generated type registration includes runrecorder.h by its name.
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/quickuitest)
target_link_libraries(quickuitest PUBLIC Qt::Core Qt::Gui Qt::Qml Qt::Quick)

# quickuitest_add_scenarios(), with which an app declares its scenario program.
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/QuickUiTestScenarios.cmake)

# The receiver of a remote controller: a library an app links into a test
# build with quickuitest_link_remote(). It drives the app with Qt Test's
# events, so it is never part of a build an app ships.
if(QUICKUITEST_BUILD_REMOTE)
    qt_add_library(quickuitestremote STATIC
        src/quickuitestremote/controller.cpp src/quickuitestremote/controller.h
        src/quickuitestremote/messagelog.cpp src/quickuitestremote/messagelog.h
        src/quickuitestremote/remote.cpp src/quickuitestremote/remote.h
        src/quickuitestremote/server.cpp src/quickuitestremote/server.h)
    target_include_directories(quickuitestremote PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(quickuitestremote
        PUBLIC Qt::Core
        PRIVATE quickuitest Qt::Gui Qt::Qml Qt::Quick Qt::Network Qt::Test)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/QuickUiTestRemote.cmake)
endif()

if(QUICKUITEST_BUILD_EXAMPLES)
    add_subdirectory(examples/counter)
endif()

if(QUICKUITEST_BUILD_TESTS)
    enable_testing()

    # The pure parts.
    qt_add_executable(tst_quickuitest tests/tst_quickuitest.cpp)
    target_link_libraries(tst_quickuitest PRIVATE quickuitest Qt::Test)
    add_test(NAME tst_quickuitest COMMAND tst_quickuitest)
    set_tests_properties(tst_quickuitest PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 120)

    # The runner, on a small window of the test's own: every
    # tests/qml/tst_*.qml under Qt Quick Test. RunProbe (the module
    # QuickUiTestTests) reads the run folders back.
    qt_add_executable(tst_scenariorunner tests/tst_scenariorunner.cpp)
    target_compile_definitions(tst_scenariorunner PRIVATE
        QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/qml")
    qt_add_qml_module(tst_scenariorunner
        URI QuickUiTestTests
        VERSION 1.0
        SOURCES tests/runprobe.h)
    target_include_directories(tst_scenariorunner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(tst_scenariorunner PRIVATE
        quickuitestplugin Qt::Gui Qt::Qml Qt::Quick Qt::QuickTest)
    add_test(NAME tst_scenariorunner COMMAND tst_scenariorunner)
    set_tests_properties(tst_scenariorunner PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 300)

    # The receiver, on a small window of the test's own.
    if(QUICKUITEST_BUILD_REMOTE)
        qt_add_executable(tst_remote tests/tst_remote.cpp)
        target_compile_definitions(tst_remote PRIVATE
            REMOTE_TEST_PAGE="${CMAKE_CURRENT_SOURCE_DIR}/tests/remote/Page.qml")
        target_link_libraries(tst_remote PRIVATE
            quickuitestremote Qt::Gui Qt::Qml Qt::Quick Qt::Network Qt::Test)
        add_test(NAME tst_remote COMMAND tst_remote)
        set_tests_properties(tst_remote PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
            TIMEOUT 120)

        # The MCP server, driving the example's test build.
        find_package(Python3 COMPONENTS Interpreter)
        if(QUICKUITEST_BUILD_EXAMPLES AND Python3_FOUND)
            add_test(NAME tst_remote_mcp COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/tst_remote_mcp.py
                ${CMAKE_CURRENT_SOURCE_DIR}/scripts/remote-mcp.py
                $<TARGET_FILE:counter_remote>)
            set_tests_properties(tst_remote_mcp PROPERTIES TIMEOUT 120)
        endif()
    endif()
endif()
