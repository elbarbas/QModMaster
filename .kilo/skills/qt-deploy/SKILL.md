---
name: qt-deploy
description: Use when deploying, packaging, or distributing a Qt 6 C++/QML application built with CMake for Windows or Linux (including Arch). Handles windeployqt, linuxdeploy, AppImage, Arch PKGBUILD, dependency validation, and versioned artifact output.
---

# Qt Application Deployment

Automated deployment pipeline for Qt 6 C++/QML applications using CMake.
Targets: Windows 10+ (x86_64), Linux x86_64 (generic), Arch Linux.
No cross-compilation — run on the target OS.

## When to Use This Skill

- User asks to "deploy", "package", "build a release", or "create an installer"
- User asks to verify deployment correctness (missing DLLs, missing .so files)
- User asks to add deployment support to a CMake project
- User asks to create AppImage, zip, or Arch package artifacts

## Prerequisites

- Qt 6.5+ installed (matching the build)
- CMake ≥ 3.22
- Release build configured (`CMAKE_BUILD_TYPE=Release`)
- Platform-specific tools:
  - **Windows:** MSVC or MinGW toolchain, `dumpbin` available
  - **Linux (generic):** `zip` installed
  - **Linux (AppImage):** `linuxdeploy-x86_64.AppImage` + `linuxdeploy-plugin-qt-x86_64.AppImage` in `deploy/`
  - **Arch:** `sudo pacman -S qt6-base cmake ninja`

## Instructions

### Step 1: CMake Integration

Ensure `CMakeLists.txt` contains the deployment block (see `references/cmake-deploy.cmake`):

```cmake
install(TARGETS ${PROJECT_NAME}
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

qt_generate_deploy_app_script(
    TARGET ${PROJECT_NAME}
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})   