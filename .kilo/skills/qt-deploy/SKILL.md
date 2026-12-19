---
name: qt-deploy
description: Use when deploying, packaging, or distributing a Qt 6 C++/QML application built with CMake for Windows or Linux (including Arch). Handles windeployqt, linuxdeploy, AppImage, Arch PKGBUILD, dependency validation, and versioned artifact output.
---

# Qt Application Deployment

Automated deployment pipeline for Qt 6 C++/QML applications using CMake.
Targets: Windows 10+ (x86_64), Linux x86_64 (generic), Linux aarch64, Arch Linux.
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
  - **Windows:** MSVC or MinGW toolchain, `dumpbin` available, `windeployqt` from Qt installation
  - **Linux (AppImage):** `linuxdeploy-<arch>.AppImage` + `linuxdeploy-plugin-qt-<arch>.AppImage` in `deploy/` or `dist/`, where `<arch>` is `x86_64` or `aarch64` (matching the target machine)
  - **Arch:** `sudo pacman -S qt6-base cmake ninja`

## Standalone Distribution

### Windows

`scripts/deploy.ps1` produces a standalone Windows package:

1. Runs `windeployqt` on the deployed `.exe` to collect all required Qt DLLs,
   plugins, QML, and translations into `dist/bin/`.
2. Copies runtime project files (e.g. `ManModbus/`, `qModMaster.ini`,
   `qModmaster.exe.manifest`) into `dist/bin/`.
3. Validates that every DLL listed by `dumpbin /dependents` is present.
4. Packages `dist/bin/` into `dist/qModMaster-v<version>-win64.zip`.

Run on the target Windows machine:

```powershell
.\.kilo\skills\qt-deploy\scripts\deploy.ps1
```

### Linux (AppImage)

AppImage is the suitable format for standalone Linux distribution. A single
`.AppImage` file bundles Qt libraries, plugins, QML, translations, and project
files, and runs on most Linux distributions without installation or system Qt
dependencies.

#### Required tools

Download from the [linuxdeploy GitHub releases](https://github.com/linuxdeploy/linuxdeploy/releases):

| File | Purpose |
|------|---------|
| `linuxdeploy-<arch>.AppImage` | Core tool — builds the AppDir and generates the `.AppImage` |
| `linuxdeploy-plugin-qt-<arch>.AppImage` | Qt plugin — detects Qt libs, plugins, QML, translations |

Where `<arch>` is `x86_64` or `aarch64`, matching the target machine's architecture.

Place both in `deploy/` or `dist/` at the project root, then make them executable:

```bash
chmod +x deploy/linuxdeploy-<arch>.AppImage deploy/linuxdeploy-plugin-qt-<arch>.AppImage
```

#### Steps

`scripts/deploy_linux.sh --appimage` detects the host architecture via `uname -m` and produces:

1. A standalone AppImage: `dist/qModMaster-v<version>-<arch>.AppImage` (where `<arch>` is `x86_64` or `aarch64`).

The AppImage build process:

1. Builds the app in Release mode and installs to `dist/`
2. Copies runtime project files (`ManModbus/`, `qModMaster.ini`,
   `qModmaster.exe.manifest`) into `dist/bin/`
3. Creates an AppDir at `dist/qModMaster-<arch>.AppDir/` with the standard
   layout (`usr/bin/`, `usr/lib/`, `share/icons/...`)
4. Extracts both linuxdeploy AppImages to temp dirs (avoids nested AppImage
   / FUSE issues)
5. Installs the Qt plugin into linuxdeploy's plugin directory structure
6. Runs linuxdeploy with `--plugin qt`, the desktop file, and optional icon
7. Moves the output to `dist/qModMaster-v<version>-<arch>.AppImage`
8. Makes the AppImage executable and verifies it was created

Run:

```bash
.kilo/skills/qt-deploy/scripts/deploy_linux.sh --appimage
```

The AppImage is self-contained: it does not require Qt to be installed on the
target system. On the target machine:

```bash
chmod +x qModMaster-v1.0-<arch>.AppImage
./qModMaster-v1.0-<arch>.AppImage
```

Note: serial port access (`/dev/ttyS0`) requires the user to be in the
`dialout` group on the target machine.

#### Platform-specific output summary

| Platform | Architecture | Command | Artifact produced |
|----------|--------------|---------|-------------------|
| Linux | x86_64 | `deploy_linux.sh --appimage` | `qModMaster-v<version>-x86_64.AppImage` only |
| Linux | aarch64 | `deploy_linux.sh --appimage` | `qModMaster-v<version>-aarch64.AppImage` only |
| Windows | x86_64 | `deploy.ps1` | `qModMaster-v<version>-win64.zip` only |

No ZIP is produced on Linux; no AppImage or installer is produced on Windows.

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
    FILENAME_VARIABLE deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
