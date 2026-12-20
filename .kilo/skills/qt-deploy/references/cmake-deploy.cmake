#=============================================================================
# cmake-deploy.cmake — Qt deployment block for qModMaster
#
# Registers install rules and generates the Qt deploy script. Supports:
#   - Qt 6.5+  -> qt_generate_deploy_app_script(... OUTPUT_SCRIPT ...)
#   - Qt 6.3-6.4 -> qt_generate_deploy_app_script(... FILENAME_VARIABLE ...)
#   - Qt 5     -> no generated script; deploy manually (windeployqt /
#                 linuxdeploy / macdeployqt)
#
# Include this in your CMakeLists.txt (after defining ${PROJECT_NAME}):
#
#   include(${CMAKE_CURRENT_LIST_DIR}/references/cmake-deploy.cmake)
#
# Platform notes:
#   - BUNDLE DESTINATION is macOS-only; guarded by APPLE.
#   - RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} applies on all platforms.
#=============================================================================

#-----------------------------------------------------------------------------
# Enforce Release build for deployment artifacts
#-----------------------------------------------------------------------------
if(NOT CMAKE_BUILD_TYPE OR CMAKE_BUILD_TYPE STREQUAL "Debug")
    message(WARNING
        "qModMaster deploy: CMAKE_BUILD_TYPE is '${CMAKE_BUILD_TYPE}'. "
        "Deployment artifacts should be built with CMAKE_BUILD_TYPE=Release.")
endif()

#-----------------------------------------------------------------------------
# Detect the Qt major version in use
#-----------------------------------------------------------------------------
set(QMOD_QT_MAJOR 0)
if(Qt6_FOUND)
    set(QMOD_QT_MAJOR 6)
elseif(Qt5_FOUND)
    set(QMOD_QT_MAJOR 5)
endif()

#-----------------------------------------------------------------------------
# Install the application target
#-----------------------------------------------------------------------------
install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(APPLE)
    install(TARGETS ${PROJECT_NAME}
        BUNDLE DESTINATION .
    )
endif()

#-----------------------------------------------------------------------------
# Generate the Qt deploy script (Qt 6.3+ only)
#-----------------------------------------------------------------------------
set(QMOD_DEPLOY_SCRIPT "" CACHE INTERNAL "Generated Qt deploy script path")

if(QMOD_QT_MAJOR EQUAL 6 AND Qt6_VERSION VERSION_GREATER_EQUAL 6.5)
    qt_generate_deploy_app_script(
        TARGET ${PROJECT_NAME}
        OUTPUT_SCRIPT _qmod_deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
    )
    set(QMOD_DEPLOY_SCRIPT "${_qmod_deploy_script}" CACHE INTERNAL "")
    install(SCRIPT ${_qmod_deploy_script})
elseif(QMOD_QT_MAJOR EQUAL 6 AND Qt6_VERSION VERSION_GREATER_EQUAL 6.3)
    qt_generate_deploy_app_script(
        TARGET ${PROJECT_NAME}
        FILENAME_VARIABLE _qmod_deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
    )
    set(QMOD_DEPLOY_SCRIPT "${_qmod_deploy_script}" CACHE INTERNAL "")
    install(SCRIPT ${_qmod_deploy_script})
elseif(QMOD_QT_MAJOR EQUAL 5)
    message(STATUS
        "qModMaster deploy: Qt 5 detected; qt_generate_deploy_app_script "
        "unavailable. Deploy manually (windeployqt / linuxdeploy / macdeployqt).")
else()
    message(FATAL_ERROR
        "qModMaster deploy: No supported Qt installation found. "
        "Requires Qt 6.3+ (Qt 6.5+ recommended for OUTPUT_SCRIPT).")
endif()
