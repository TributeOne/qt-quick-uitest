# Copyright (c) 2026 qt-quick-uitest contributors
# SPDX-License-Identifier: BSD-3-Clause

# quickuitest_link_remote: links the receiver of a remote controller
# (src/quickuitestremote) to a program of an app's test build.
#
#   quickuitest_link_remote(<target>)
#
# The program then calls QuickUiTest::Remote::start() once its application
# object exists. The receiver exists only where the harness was configured
# with QUICKUITEST_BUILD_REMOTE=ON, and it is for test builds: never link
# it to the program an app ships.

function(quickuitest_link_remote target)
    if(NOT TARGET quickuitestremote)
        message(FATAL_ERROR
            "quickuitest_link_remote: set QUICKUITEST_BUILD_REMOTE=ON before the harness is added")
    endif()
    # In the caller's folder: an imported target is known only below the
    # folder that found it, and the receiver's Qt modules were found for the
    # harness's own folder.
    find_package(Qt6 REQUIRED COMPONENTS Gui Qml Quick Network Test)
    target_link_libraries(${target} PRIVATE quickuitestremote)
endfunction()
