#=============================================================================
# qModMaster — CMakeLists.txt compatible with Qt 5 and Qt 6
#=============================================================================
# Detects the Qt backend at configure time and abstracts the Qt 5 vs Qt 6
# differences (package names, imported targets, executable/resource commands,
# and the deploy-script OUTPUT_SCRIPT) behind a small set of QMOD_* macros.
#
# Usage:
#   cmake -S . -B build -DQT_MAJOR_VERSION=6   # force Qt 6
#   cmake -S . -B build -DQT_MAJOR_VERSION=5   # force Qt 5
#   cmake -S . -B build                          # AUTO: prefer 6, fall back to 5
#=============================================================================

cmake_minimum_required(VERSION 3.16)
project(qModMaster VERSION 1.0.0 LANGUAGES C CXX)

#-----------------------------------------------------------------------------
# Common settings (identical for both Qt backends)
#-----------------------------------------------------------------------------
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

#-----------------------------------------------------------------------------
# Qt backend selection
#-----------------------------------------------------------------------------
# QT_MAJOR_VERSION: AUTO (default) | 5 | 6
set(QT_MAJOR_VERSION "AUTO" CACHE STRING "Qt major version to use: AUTO, 5, or 6")

# Modules this application needs. Adjust as required.
set(QMOD_QT_MODULES Core Gui Network Widgets)

# Normalized results (set by the detection block below)
set(QMOD_QT_BACKEND 0)            # 0 = none, 5 = Qt 5, 6 = Qt 6
set(QMOD_QT_FOUND FALSE)
set(QMOD_QT_VERSION_MAJOR 0)
set(QMOD_QT_VERSION_MINOR 0)
set(QMOD_QT_VERSION_PATCH 0)
set(QMOD_QT_VERSION_STRING "")

#-----------------------------------------------------------------------------
# Detect a Qt installation. find_package(... QUIET) never hard-fails, so we
# can try Qt 6 first, then Qt 5, and only FATAL_ERROR if neither is present.
#-----------------------------------------------------------------------------
if(QT_MAJOR_VERSION STREQUAL "6")
    find_package(Qt6 QUIET COMPONENTS ${QMOD_QT_MODULES})
    if(Qt6_FOUND)
        set(QMOD_QT_BACKEND 6)
        set(QMOD_QT_FOUND TRUE)
        set(QMOD_QT_VERSION_MAJOR ${Qt6_VERSION_MAJOR})
        set(QMOD_QT_VERSION_MINOR ${Qt6_VERSION_MINOR})
        set(QMOD_QT_VERSION_PATCH ${Qt6_VERSION_PATCH})
        set(QMOD_QT_VERSION_STRING "${Qt6_VERSION}")
        if(QMOD_QT_VERSION_STRING STREQUAL "")
            set(QMOD_QT_VERSION_STRING "${Qt6_VERSION_STRING}")
        endif()
    endif()
elseif(QT_MAJOR_VERSION STREQUAL "5")
    find_package(Qt5 QUIET COMPONENTS ${QMOD_QT_MODULES})
    if(Qt5_FOUND)
        set(QMOD_QT_BACKEND 5)
        set(QMOD_QT_FOUND TRUE)
        set(QMOD_QT_VERSION_MAJOR ${Qt5_VERSION_MAJOR})
        set(QMOD_QT_VERSION_MINOR ${Qt5_VERSION_MINOR})
        set(QMOD_QT_VERSION_PATCH ${Qt5_VERSION_PATCH})
        set(QMOD_QT_VERSION_STRING "${Qt5_VERSION}")
        if(QMOD_QT_VERSION_STRING STREQUAL "")
            set(QMOD_QT_VERSION_STRING "${Qt5_VERSION_STRING}")
        endif()
    endif()
else()
    # AUTO: prefer Qt 6, fall back to Qt 5
    find_package(Qt6 QUIET COMPONENTS ${QMOD_QT_MODULES})
    if(Qt6_FOUND)
        set(QMOD_QT_BACKEND 6)
        set(QMOD_QT_FOUND TRUE)
        set(QMOD_QT_VERSION_MAJOR ${Qt6_VERSION_MAJOR})
        set(QMOD_QT_VERSION_MINOR ${Qt6_VERSION_MINOR})
        set(QMOD_QT_VERSION_PATCH ${Qt6_VERSION_PATCH})
        set(QMOD_QT_VERSION_STRING "${Qt6_VERSION}")
        if(QMOD_QT_VERSION_STRING STREQUAL "")
            set(QMOD_QT_VERSION_STRING "${Qt6_VERSION_STRING}")
        endif()
    else()
        find_package(Qt5 QUIET COMPONENTS ${QMOD_QT_MODULES})
        if(Qt5_FOUND)
            set(QMOD_QT_BACKEND 5)
            set(QMOD_QT_FOUND TRUE)
            set(QMOD_QT_VERSION_MAJOR ${Qt5_VERSION_MAJOR})
            set(QMOD_QT_VERSION_MINOR ${Qt5_VERSION_MINOR})
            set(QMOD_QT_VERSION_PATCH ${Qt5_VERSION_PATCH})
            set(QMOD_QT_VERSION_STRING "${Qt5_VERSION}")
            if(QMOD_QT_VERSION_STRING STREQUAL "")
                set(QMOD_QT_VERSION_STRING "${Qt5_VERSION_STRING}")
            endif()
        endif()
    endif()
endif()

if(NOT QMOD_QT_FOUND)
    message(FATAL_ERROR
        "No compatible Qt installation found. Tried Qt 6 and Qt 5 with components: ${QMOD_QT_MODULES}")
endif()

message(STATUS "qModMaster: using Qt ${QMOD_QT_VERSION_STRING} (major version ${QMOD_QT_BACKEND})")

#-----------------------------------------------------------------------------
# Abstraction layer — hide Qt 5 vs Qt 6 differences
#-----------------------------------------------------------------------------

# QMOD_QT_LIB(<module> <out_var>)
#   Returns the imported target name for a Qt module:
#     Qt 6 -> Qt6::Core, Qt6::Gui, ...
#     Qt 5 -> Qt5::Core, Qt5::Gui, ...
function(QMOD_QT_LIB module out_var)
    if(QMOD_QT_BACKEND EQUAL 6)
        set(${out_var} "Qt6::${module}" PARENT_SCOPE)
    else()
        set(${out_var} "Qt5::${module}" PARENT_SCOPE)
    endif()
endfunction()

# QMOD_LINK_QT(<target> <module> ...)
#   Links the Qt module targets appropriate for the detected backend.
function(QMOD_LINK_QT target)
    set(libs "")
    foreach(mod ${ARGN})
        QMOD_QT_LIB(${mod} _lib)
        list(APPEND libs ${_lib})
    endforeach()
    target_link_libraries(${target} PRIVATE ${libs})
endfunction()

# QMOD_ADD_EXECUTABLE(<name> [WIN32|MACOSX_BUNDLE] <source> ...)
#   Qt 6 (>= 6.2): qt_add_executable (handles AUTOMOC/AUTOUIC/AUTORCC)
#   Qt 5 / Qt 6 < 6.2: plain add_executable with AUTOMOC/AUTOUIC/AUTORCC on.
function(QMOD_ADD_EXECUTABLE name)
    if(QMOD_QT_BACKEND EQUAL 6 AND QMOD_QT_VERSION_MINOR GREATER_EQUAL 2)
        qt_add_executable(${name} ${ARGN})
    else()
        add_executable(${name} ${ARGN})
        set_target_properties(${name} PROPERTIES
            AUTOMOC ON
            AUTOUIC ON
            AUTORCC ON
        )
    endif()
endfunction()

# QMOD_GENERATE_DEPLOY_SCRIPT(<target> <out_var>)
#   Qt 6 (>= 6.5): qt_generate_deploy_app_script(... OUTPUT_SCRIPT <var> ...)
#   Qt 6 (6.3 - 6.4): ... FILENAME_VARIABLE <var>
#   Qt 5 / Qt 6 < 6.3: no equivalent; <out_var> is left empty and the user
#   must deploy manually (windeployqt / linuxdeploy / macdeployqt).
#
#   FILENAME_VARIABLE equivalent: _qmod_deploy_script captures the generated
#   script path (Qt 6), then is copied into the caller's <out_var>.
function(QMOD_GENERATE_DEPLOY_SCRIPT target out_var)
    set(${out_var} "" PARENT_SCOPE)
    if(QMOD_QT_BACKEND EQUAL 6 AND QMOD_QT_VERSION_MINOR GREATER_EQUAL 5)
        set(_qmod_deploy_script "")
        qt_generate_deploy_app_script(
            TARGET ${target}
            OUTPUT_SCRIPT _qmod_deploy_script
            NO_UNSUPPORTED_PLATFORM_ERROR
        )
        # Propagate the generated filename into the caller's variable.
        set(${out_var} "${_qmod_deploy_script}" PARENT_SCOPE)
    elseif(QMOD_QT_BACKEND EQUAL 6 AND QMOD_QT_VERSION_MINOR GREATER_EQUAL 3)
        set(_qmod_deploy_script "")
        qt_generate_deploy_app_script(
            TARGET ${target}
            FILENAME_VARIABLE _qmod_deploy_script
            NO_UNSUPPORTED_PLATFORM_ERROR
        )
        # Propagate the generated filename into the caller's variable.
        set(${out_var} "${_qmod_deploy_script}" PARENT_SCOPE)
    else()
        message(STATUS
            "Qt ${QMOD_QT_VERSION_STRING}: qt_generate_deploy_app_script unavailable; deploy manually.")
    endif()
endfunction()

#-----------------------------------------------------------------------------
# Bundled libmodbus static library
#-----------------------------------------------------------------------------
add_library(qmod_libmodbus STATIC
    3rdparty/libmodbus/modbus.c 3rdparty/libmodbus/modbus.h
    3rdparty/libmodbus/modbus-data.c
    3rdparty/libmodbus/modbus-rtu.c
    3rdparty/libmodbus/modbus-tcp.c
    3rdparty/libmodbus/modbus-private.h
    3rdparty/libmodbus/config.h
)
target_include_directories(qmod_libmodbus PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/libmodbus
)
if(UNIX)
    target_compile_definitions(qmod_libmodbus PRIVATE _TTY_POSIX_)
elseif(WIN32)
    target_compile_definitions(qmod_libmodbus PUBLIC
        WINVER=0x0501
        _TTY_WIN_
        $<$<BOOL:${WIN32}>:DLLBUILD>
    )
    target_link_libraries(qmod_libmodbus PUBLIC
        setupapi
        ws2_32
        wsock32
    )
endif()

#-----------------------------------------------------------------------------
# Core library (no UI globals, no direct libmodbus linking)
#-----------------------------------------------------------------------------
add_library(qmod_core STATIC
    3rdparty/QsLog/QsLog.cpp 3rdparty/QsLog/QsLog.h
    3rdparty/QsLog/QsLogDest.cpp 3rdparty/QsLog/QsLogDest.h
    3rdparty/QsLog/QsLogDestConsole.cpp 3rdparty/QsLog/QsLogDestConsole.h
    3rdparty/QsLog/QsLogDestFile.cpp 3rdparty/QsLog/QsLogDestFile.h
    3rdparty/QsLog/QsLogDisableForThisFile.h
    3rdparty/QsLog/QsLogLevel.h
    src/eutils.cpp src/eutils.h
    src/modbusadapter.cpp src/modbusadapter.h
    src/modbuscommsettings.cpp src/modbuscommsettings.h
    src/modbusvalidator.cpp src/modbusvalidator.h
    src/rawdatamodel.cpp src/rawdatamodel.h
    src/registersdatadelegate.cpp src/registersdatadelegate.h
    src/registersmodel.cpp src/registersmodel.h
)
target_include_directories(qmod_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/QsLog
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/libmodbus
)
target_compile_definitions(qmod_core PUBLIC
    QS_LOG_LINE_NUMBERS
    $<$<BOOL:${WIN32}>:DLLBUILD>
)
QMOD_LINK_QT(qmod_core Core Gui Widgets)

#-----------------------------------------------------------------------------
# Executable
#-----------------------------------------------------------------------------
QMOD_ADD_EXECUTABLE(qModMaster WIN32 MACOSX_BUNDLE
    forms/about.cpp forms/about.h forms/about.ui
    forms/busmonitor.cpp forms/busmonitor.h forms/busmonitor.ui
    src/mainwindow.ui
    forms/settings.cpp forms/settings.h forms/settings.ui
    forms/settingsmodbusrtu.cpp forms/settingsmodbusrtu.h forms/settingsmodbusrtu.ui
    forms/settingsmodbustcp.cpp forms/settingsmodbustcp.h forms/settingsmodbustcp.ui
    forms/tools.cpp forms/tools.h forms/tools.ui
    src/infobar.cpp src/infobar.h
    src/main.cpp
    src/mainwindow.cpp src/mainwindow.h
    src/rawdatadelegate.cpp src/rawdatadelegate.h
)

target_include_directories(qModMaster PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    3rdparty/QsLog
    3rdparty/libmodbus
)

target_link_libraries(qModMaster PRIVATE qmod_core qmod_libmodbus)

#-----------------------------------------------------------------------------
# Link Qt modules (backend-abstracted imported targets)
#-----------------------------------------------------------------------------
QMOD_LINK_QT(qModMaster Core Gui Network Widgets)

#-----------------------------------------------------------------------------
# Resources — register icons under the /icons prefix
#   Qt 6: qt_add_resources(target ... PREFIX ... BASE ... FILES ...)
#   Qt 5: qt5_add_resources consumes a .qrc file, so we generate one
#         (FILENAME_VARIABLE = qmod_icon_qrc) and add it to the target.
#-----------------------------------------------------------------------------
set(icons_resource_files
    "icons/China-flag-16.png"
    "icons/Close-16.png"
    "icons/Header16.png"
    "icons/TV-16.png"
    "icons/Taiwan-flag-16.png"
    "icons/bullet-green-16.png"
    "icons/bullet-red-16.png"
    "icons/close8-black.png"
    "icons/close8-red.png"
    "icons/connect-24.png"
    "icons/cyclic-process-16.png"
    "icons/data-sort-16.png"
    "icons/document-export-16.png"
    "icons/document-import-16.png"
    "icons/edit-16.png"
    "icons/edit-clear-16.png"
    "icons/ethernet-port-16.png"
    "icons/exit-16.png"
    "icons/help-desk-icon-16.png"
    "icons/info-sign-16.png"
    "icons/options-16.png"
    "icons/play-16.png"
    "icons/plug-connect-16.png"
    "icons/plug-disconnect-16.png"
    "icons/reset-16.png"
    "icons/save-16.png"
    "icons/serial-pot-16.png"
    "icons/text-x-log-16.png"
    "icons/tools-16.png"
    "icons/usa-flag-16.png"
)

if(QMOD_QT_BACKEND EQUAL 6)
    qt_add_resources(qModMaster "icons"
        PREFIX "/icons"
        BASE "icons"
        FILES ${icons_resource_files}
    )
else()
    set(qmod_icon_qrc "${CMAKE_CURRENT_BINARY_DIR}/icons.qrc")
    file(WRITE "${qmod_icon_qrc}" "<RCC>\n<qresource prefix=\"/icons\">\n")
    foreach(f ${icons_resource_files})
        file(APPEND "${qmod_icon_qrc}" "  <file>icons/${f}</file>\n")
    endforeach()
    file(APPEND "${qmod_icon_qrc}" "</qresource>\n</RCC>\n")
    qt5_add_resources(_qmod_rcc "${qmod_icon_qrc}")
    target_sources(qModMaster PRIVATE ${_qmod_rcc})
endif()

#-----------------------------------------------------------------------------
# Platform-specific definitions / libraries
#-----------------------------------------------------------------------------
if(UNIX)
    target_compile_definitions(qModMaster PRIVATE _TTY_POSIX_)
endif()

if(WIN32)
    target_compile_definitions(qModMaster PRIVATE
        WINVER=0x0501
        _TTY_WIN_
    )
    target_link_libraries(qModMaster PRIVATE
        setupapi
        ws2_32
        wsock32
    )
endif()

#-----------------------------------------------------------------------------
# Install
#-----------------------------------------------------------------------------
install(TARGETS qModMaster
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

#-----------------------------------------------------------------------------
# Deployment script (Qt 6 only; OUTPUT_SCRIPT abstraction)
#-----------------------------------------------------------------------------
QMOD_GENERATE_DEPLOY_SCRIPT(qModMaster qmod_deploy_script)
if(qmod_deploy_script)
    install(SCRIPT ${qmod_deploy_script})
endif()

#-----------------------------------------------------------------------------
# Tests (optionally enable CTest; require only Core/Gui/Widgets for app)
#-----------------------------------------------------------------------------
include(CTest)
if(BUILD_TESTING)
    if(QMOD_QT_BACKEND EQUAL 6)
        find_package(Qt6 QUIET COMPONENTS Test)
        if(NOT TARGET Qt6::Test)
            message(FATAL_ERROR "BUILD_TESTING is enabled but the Qt 6 Test module was not found.")
        endif()
    else()
        find_package(Qt5 QUIET COMPONENTS Test)
        if(NOT TARGET Qt5::Test)
            message(FATAL_ERROR "BUILD_TESTING is enabled but the Qt 5 Test module was not found.")
        endif()
    endif()
    add_subdirectory(tests)
endif()
