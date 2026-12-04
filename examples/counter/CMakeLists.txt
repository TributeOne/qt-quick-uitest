# Copyright (c) 2026 qt-quick-uitest contributors
# SPDX-License-Identifier: BSD-3-Clause

# The example: a small app, Counter, and its scenario program. Added by the
# repo's CMakeLists.txt where QUICKUITEST_BUILD_EXAMPLES is ON; an app of its
# own fetches the harness with FetchContent instead (see the README).
#
#   counterapp          the app's QML (qml/) as the module Counter, a static
#                       library that both programs below link
#   counter             the app as a person starts it
#   counter_scenarios   the scenario program: Qt Quick Test runs
#                       scenarios/tst_scenarios.qml against the module Counter
#   counter_remote      the app with the receiver of a remote controller,
#                       where QUICKUITEST_BUILD_REMOTE is ON
#
# The scenarios lie in a folder of their own, so the app's QML import scan
# finds nothing of them.

# The app's id: the folder of its data, also inside the scenario program's
# container on an iPhone.
set(COUNTER_APP_ID "com.example.counter")
# The scenario program's bundle id on an iPhone. A start script passes one
# that the signing team can register.
set(COUNTER_SCENARIOS_BUNDLE_ID "com.example.counter.scenarios" CACHE STRING
    "Bundle id of the example's scenario program on an iPhone")

# The bundle id of the app with the receiver on an iPhone, as above.
set(COUNTER_REMOTE_BUNDLE_ID "com.example.counter.remote" CACHE STRING
    "Bundle id of the example app with the receiver on an iPhone")

# At the module's root, as the harness's own QML files are.
set_source_files_properties(qml/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)
qt_add_library(counterapp STATIC)
qt_add_qml_module(counterapp
    URI Counter
    VERSION 1.0
    QML_FILES qml/Main.qml)
target_link_libraries(counterapp PUBLIC Qt::Gui Qt::Qml Qt::Quick)

qt_add_executable(counter main.cpp)
target_link_libraries(counter PRIVATE counterappplugin Qt::Gui Qt::Qml Qt::Quick)
if(IOS)
    set_target_properties(counter PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_GUI_IDENTIFIER "${COUNTER_APP_ID}"
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${COUNTER_APP_ID}")
endif()

quickuitest_add_scenarios(counter_scenarios
    SOURCES scenarios/tst_scenarios.cpp
    SCENARIO_DIR scenarios
    QML_IMPORT_ROOTS ${CMAKE_CURRENT_SOURCE_DIR}/qml
    BUNDLE_ID ${COUNTER_SCENARIOS_BUNDLE_ID})
# What a scenario file reads from the run (the singleton ScenarioRun), as a
# QML module, so qmllint knows it.
qt_add_qml_module(counter_scenarios
    URI CounterScenarios
    VERSION 1.0
    SOURCES scenarios/scenariorun.h)
target_include_directories(counter_scenarios PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/scenarios)
target_compile_definitions(counter_scenarios PRIVATE COUNTER_APP_ID="${COUNTER_APP_ID}")
target_link_libraries(counter_scenarios PRIVATE counterappplugin)

# The app as a test build that a remote controller drives. A target of its
# own: the app itself never links the receiver.
if(QUICKUITEST_BUILD_REMOTE)
    qt_add_executable(counter_remote remote/main.cpp)
    target_link_libraries(counter_remote PRIVATE counterappplugin Qt::Gui Qt::Qml Qt::Quick)
    quickuitest_link_remote(counter_remote)
    if(IOS)
        set_target_properties(counter_remote PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_GUI_IDENTIFIER "${COUNTER_REMOTE_BUNDLE_ID}"
            XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${COUNTER_REMOTE_BUNDLE_ID}")
    endif()
endif()
