cmake_minimum_required(VERSION 3.16)
project(qModMaster VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Gui Network)
find_package(Qt6 OPTIONAL_COMPONENTS Widgets)

qt_standard_project_setup()

# The vendored libmodbus sources in 3rdparty/libmodbus already contain the
# observer-callback support (modbus_direction_t, MODBUS_DIR_TX/RX,
# modbus_set_observe_callback).
set(LIBMODBUS_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/libmodbus)

qt_add_executable(qModMaster WIN32 MACOSX_BUNDLE
    3rdparty/QsLog/QsLog.cpp 3rdparty/QsLog/QsLog.h
    3rdparty/QsLog/QsLogDest.cpp 3rdparty/QsLog/QsLogDest.h
    3rdparty/QsLog/QsLogDestConsole.cpp 3rdparty/QsLog/QsLogDestConsole.h
    3rdparty/QsLog/QsLogDestFile.cpp 3rdparty/QsLog/QsLogDestFile.h
    3rdparty/QsLog/QsLogDisableForThisFile.h
    3rdparty/QsLog/QsLogLevel.h
    ${LIBMODBUS_SRC_DIR}/modbus.c ${LIBMODBUS_SRC_DIR}/modbus.h
    ${LIBMODBUS_SRC_DIR}/modbus-data.c
    ${LIBMODBUS_SRC_DIR}/modbus-rtu.c
    ${LIBMODBUS_SRC_DIR}/modbus-tcp.c
    forms/about.cpp forms/about.h forms/about.ui
    forms/busmonitor.cpp forms/busmonitor.h forms/busmonitor.ui
    src/mainwindow.ui
    forms/settings.cpp forms/settings.h forms/settings.ui
    forms/settingsmodbusrtu.cpp forms/settingsmodbusrtu.h forms/settingsmodbusrtu.ui
    forms/settingsmodbustcp.cpp forms/settingsmodbustcp.h forms/settingsmodbustcp.ui
    forms/tools.cpp forms/tools.h forms/tools.ui
    src/eutils.cpp src/eutils.h
    src/infobar.cpp src/infobar.h
    src/main.cpp
    src/mainwindow.cpp src/mainwindow.h
    src/modbusadapter.cpp src/modbusadapter.h
    src/modbuscommsettings.cpp src/modbuscommsettings.h
    src/rawdatadelegate.cpp src/rawdatadelegate.h
    src/rawdatamodel.cpp src/rawdatamodel.h
    src/registersdatadelegate.cpp src/registersdatadelegate.h
    src/registersmodel.cpp src/registersmodel.h
)
target_include_directories(qModMaster PRIVATE
    3rdparty/QsLog
    ${LIBMODBUS_SRC_DIR}
)

target_compile_definitions(qModMaster PRIVATE
    QS_LOG_LINE_NUMBERS
)

target_link_libraries(qModMaster PRIVATE
    Qt::Core
    Qt::Gui
    Qt::Network
)

# Resources:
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

qt_add_resources(qModMaster "icons"
    PREFIX
        "/icons"
    BASE
        "icons"
    FILES
        ${icons_resource_files}
)

target_link_libraries(qModMaster PRIVATE
    Qt::Core
    Qt::Gui
    Qt::Network
    Qt::Widgets
)

if(UNIX)
    target_compile_definitions(qModMaster PRIVATE
        _TTY_POSIX_
    )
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

install(TARGETS ${PROJECT_NAME}
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

qt_generate_deploy_app_script(
    TARGET ${PROJECT_NAME}
    FILENAME_VARIABLE deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
