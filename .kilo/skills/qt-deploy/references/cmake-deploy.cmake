#=============================================================================
# Qt deployment — compatible with Qt 5 and Qt 6
#=============================================================================
# Abstracts the Qt 5 vs Qt 6 differences for generating a deployment script.
# Qt 6 (>= 6.5): qt_generate_deploy_app_script(... OUTPUT_SCRIPT <var> ...)
# Qt 6 (6.3 - 6.4): ... FILENAME_VARIABLE <var> ...
# Qt 5 / Qt 6 < 6.3: no equivalent; deploy manually (windeployqt /
# linuxdeploy / macdeployqt).
#=============================================================================

# Detect Qt backend (Qt 6 preferred, fall back to Qt 5) unless forced.
if(NOT DEFINED QMOD_QT_BACKEND)
    set(QMOD_QT_BACKEND 0)
    set(QMOD_QT_VERSION_MAJOR 0)
    set(QMOD_QT_VERSION_MINOR 0)
    set(QMOD_QT_VERSION_STRING "")

    find_package(Qt6 QUIET COMPONENTS Core)
    if(Qt6_FOUND)
        set(QMOD_QT_BACKEND 6)
        set(QMOD_QT_VERSION_MAJOR ${Qt6_VERSION_MAJOR})
        set(QMOD_QT_VERSION_MINOR ${Qt6_VERSION_MINOR})
        set(QMOD_QT_VERSION_STRING "${Qt6_VERSION}")
        if(QMOD_QT_VERSION_STRING STREQUAL "")
            set(QMOD_QT_VERSION_STRING "${Qt6_VERSION_STRING}")
        endif()
    else()
        find_package(Qt5 QUIET COMPONENTS Core)
        if(Qt5_FOUND)
            set(QMOD_QT_BACKEND 5)
            set(QMOD_QT_VERSION_MAJOR ${Qt5_VERSION_MAJOR})
            set(QMOD_QT_VERSION_MINOR ${Qt5_VERSION_MINOR})
            set(QMOD_QT_VERSION_STRING "${Qt5_VERSION}")
            if(QMOD_QT_VERSION_STRING STREQUAL "")
                set(QMOD_QT_VERSION_STRING "${Qt5_VERSION_STRING}")
            endif()
        endif()
    endif()

    if(QMOD_QT_BACKEND EQUAL 0)
        message(FATAL_ERROR
            "No Qt installation found (tried Qt 6 and Qt 5).")
    endif()
endif()

install(TARGETS ${PROJECT_NAME}
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# QMOD_GENERATE_DEPLOY_SCRIPT(<target> <out_var>)
#   Qt 6 (>= 6.5): qt_generate_deploy_app_script(... OUTPUT_SCRIPT <var> ...)
#   Qt 6 (6.3 - 6.4): ... FILENAME_VARIABLE <var>
#   Qt 5 / Qt 6 < 6.3: <out_var> left empty; deploy manually.
function(QMOD_GENERATE_DEPLOY_SCRIPT target out_var)
    set(${out_var} "" PARENT_SCOPE)
    if(QMOD_QT_BACKEND EQUAL 6 AND QMOD_QT_VERSION_MINOR GREATER_EQUAL 5)
        set(_qmod_deploy_script "")
        qt_generate_deploy_app_script(
            TARGET ${target}
            OUTPUT_SCRIPT _qmod_deploy_script
            NO_UNSUPPORTED_PLATFORM_ERROR
        )
        set(${out_var} "${_qmod_deploy_script}" PARENT_SCOPE)
    elseif(QMOD_QT_BACKEND EQUAL 6 AND QMOD_QT_VERSION_MINOR GREATER_EQUAL 3)
        set(_qmod_deploy_script "")
        qt_generate_deploy_app_script(
            TARGET ${target}
            FILENAME_VARIABLE _qmod_deploy_script
            NO_UNSUPPORTED_PLATFORM_ERROR
        )
        set(${out_var} "${_qmod_deploy_script}" PARENT_SCOPE)
    else()
        message(STATUS
            "Qt ${QMOD_QT_VERSION_STRING}: qt_generate_deploy_app_script unavailable; deploy manually.")
    endif()
endfunction()

QMOD_GENERATE_DEPLOY_SCRIPT(${PROJECT_NAME} deploy_script)
if(deploy_script)
    install(SCRIPT ${deploy_script})
endif()
