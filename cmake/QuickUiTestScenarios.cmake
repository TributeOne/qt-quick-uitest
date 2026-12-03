# Copyright (c) 2026 qt-quick-uitest contributors
# SPDX-License-Identifier: BSD-3-Clause

# quickuitest_add_scenarios: declares an app's scenario program, the
# executable in which Qt Quick Test runs the app's scenarios.
#
#   quickuitest_add_scenarios(<target>
#       SOURCES <file>...            the program's C++ sources (its main())
#       SCENARIO_DIR <dir>           the folder of tst_*.qml and the scenarios
#       [QML_IMPORT_ROOTS <dir>...]  the app's own QML folders
#       [BUNDLE_ID <id>]             the bundle id on an iPhone
#       [INFO_PLIST <file>])         an Info.plist template of the app's own
#
# The target is created here, linked to the harness and to Qt Quick Test, and
# gets the definition QUICK_TEST_SOURCE_DIR for quick_test_main_with_setup().
# The app links its own QML modules to it and may add a QML module of its own
# to the target (qt_add_qml_module) for what its scenarios read from the run.
#
# On a desktop the scenario files are read from SCENARIO_DIR at run time, so
# a changed scenario needs no build. On an iPhone nobody can read the source
# tree: every *.qml of SCENARIO_DIR is embedded as the resource ":/scenarios"
# and the program is an app bundle of its own, so a changed scenario needs a
# build there.

function(quickuitest_add_scenarios target)
    cmake_parse_arguments(PARSE_ARGV 1 arg
        "" "SCENARIO_DIR;BUNDLE_ID;INFO_PLIST" "SOURCES;QML_IMPORT_ROOTS")
    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR
            "quickuitest_add_scenarios: unknown arguments: ${arg_UNPARSED_ARGUMENTS}")
    endif()
    if(NOT arg_SOURCES)
        message(FATAL_ERROR "quickuitest_add_scenarios: SOURCES is required")
    endif()
    if(NOT arg_SCENARIO_DIR)
        message(FATAL_ERROR "quickuitest_add_scenarios: SCENARIO_DIR is required")
    endif()
    get_filename_component(scenario_dir "${arg_SCENARIO_DIR}" ABSOLUTE)

    # In the caller's folder: an imported target is known only below the
    # folder that found it, and the harness found Qt for its own folder. An
    # app that fetches the harness may not use Qt Quick Test anywhere else.
    find_package(Qt6 REQUIRED COMPONENTS Gui Qml Quick QuickTest)

    qt_add_executable(${target} ${arg_SOURCES})
    target_link_libraries(${target} PRIVATE
        quickuitest quickuitestplugin Qt::Gui Qt::Qml Qt::Quick Qt::QuickTest)

    if(IOS)
        # Qt Quick Test lists and loads the files from the resource. BASE
        # keeps their names as they are in the folder.
        file(GLOB scenario_files CONFIGURE_DEPENDS "${scenario_dir}/*.qml")
        qt_add_resources(${target} quickuitest_scenarios
            PREFIX /scenarios
            BASE "${scenario_dir}"
            FILES ${scenario_files})
        target_compile_definitions(${target} PRIVATE QUICK_TEST_SOURCE_DIR=":/scenarios")

        set_target_properties(${target} PROPERTIES MACOSX_BUNDLE TRUE)
        if(arg_BUNDLE_ID)
            set_target_properties(${target} PROPERTIES
                MACOSX_BUNDLE_GUI_IDENTIFIER "${arg_BUNDLE_ID}"
                XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${arg_BUNDLE_ID}")
        endif()
        if(arg_INFO_PLIST)
            get_filename_component(info_plist "${arg_INFO_PLIST}" ABSOLUTE)
            set_target_properties(${target} PROPERTIES MACOSX_BUNDLE_INFO_PLIST "${info_plist}")
        endif()
    else()
        target_compile_definitions(${target} PRIVATE QUICK_TEST_SOURCE_DIR="${scenario_dir}")
    endif()

    # A static Qt (iOS) links Qt's own QML plugins by what the QML files
    # import. qmlimportscanner walks the target's source folder; the
    # scenarios, the app's QML and the harness's QML are named here, since
    # each may lie elsewhere.
    if(QT_FEATURE_static)
        set_target_properties(${target} PROPERTIES
            QT_QML_IMPORT_SCANNER_EXTRA_ROOT_PATHS
                "${scenario_dir};${arg_QML_IMPORT_ROOTS};${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../qml")
        qt_import_qml_plugins(${target})
    endif()
endfunction()
