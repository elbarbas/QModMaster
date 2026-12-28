---
name: qt-deploy
description: Use when deploying, packaging, or distributing a Qt C++/QML application built with CMake for Windows or Linux (including Arch). Handles windeployqt, linuxdeploy, AppImage, ZIP packaging, dependency validation, and versioned artifact output.
---

# Qt Application Deployment

Automated deployment pipeline for Qt C++/QML applications using CMake.
Targets: Windows 10+ (x86_64 / win64), Linux x86_64, and Linux aarch64.
No cross-compilation — run each script on the target OS and architecture.

## When to Use This Skill

- User asks to "deploy", "package", "build a release", or "create an installer"
- User asks to verify deployment correctness (missing DLLs, missing `.so` files)
- User asks to add deployment support to a CMake project
- User asks to create AppImage or ZIP artifacts

## Prerequisites

- Qt matching the project's build (see `CMakeLists.txt`; it supports Qt 5 and
  Qt 6, preferring Qt 6 and falling back to Qt 5 when `QT_MAJOR_VERSION=AUTO`).
  `qt_generate_deploy_app_script()` in the CMake integration requires Qt 6.3+.
- CMake ≥ 3.16 (the project's minimum; CMake ≥ 3.22 recommended)
- Release build (`deploy_linux.sh` and `deploy.ps1` configure Release for you)
- Platform-specific tools:
  - **Windows 64-bit (win64):** 64-bit Windows and 64-bit PowerShell (5.1+ or
    pwsh), CMake, Ninja, MSVC or MinGW Qt kit (e.g. `msvc2022_64` or
    `mingw_64`), `windeployqt.exe`, and `dumpbin` or `objdump` for dependency
    validation (`dumpbin` is auto-located through Visual Studio's `vswhere`
    when it is not already on `PATH`).
  - **Linux (AppImage + ZIP):** CMake, `qmake` from the matching Qt
    installation, `zip` (required for the ZIP artifact), and
    `linuxdeploy-<arch>.AppImage` + `linuxdeploy-plugin-qt-<arch>.AppImage`
    in `deploy/` or `dist/`, where `<arch>` is `x86_64` or `aarch64` matching
    the host (`uname -m`). `readelf`/`objdump` (usually from binutils) are used
    to verify the built binary and detect its Qt major version.
  - **Arch Linux:** `sudo pacman -S --needed base-devel cmake ninja zip` plus
    the Qt base package matching the build (`qt6-base`, or Qt 5 packages if
    building with Qt 5).

## Configuration

Both platform scripts support optional project configuration files in the
project root: `deploy.conf` (bash) and `deploy.conf.ps1` (PowerShell). See
`references/deploy.conf.example`. Precedence is:

```
built-in defaults < deploy.conf / deploy.conf.ps1 < environment variables < command line
```

`RUNTIME_FILES` can be set in the config file (bash array or comma-separated)
or through the environment (comma-separated).

## Standalone Distribution

### Windows (win64)

`scripts/deploy.ps1` (and the equivalent dispatcher target
`scripts/deploy_windows.ps1`) produces a standalone Windows 64-bit package:

1. Configures and builds the app in Release mode with the selected Qt
   installation (`CMAKE_PREFIX_PATH`) and installs to `dist/`.
2. Runs `windeployqt` on the deployed `.exe` to collect all required Qt DLLs,
   plugins, QML, and translations into `dist/bin/`.
3. Copies runtime project files (e.g. `ManModbus/`, `qModMaster.ini`,
   `qModmaster.exe.manifest`) into `dist/bin/`.
4. Validates the executable and every DLL under `dist/bin/` with
   `dumpbin /dependents` (or `objdump -p` under MinGW). Dependencies found in
   `dist/bin/` or Windows system directories are accepted; API-set DLLs
   (`api-ms-win-*`, `ext-ms-win-*`) are skipped.
5. Packages the contents of `dist/bin/` at the ZIP root into
   `dist/qModMaster-v<version>-win64.zip`.

Run on the target Windows 64-bit machine with 64-bit PowerShell:

```powershell
.\.kilo\skills\qt-deploy\scripts\deploy.ps1 -QtDir "C:\Qt\<version>\msvc2022_64"
```

Optional parameters:

```powershell
.\.kilo\skills\qt-deploy\scripts\deploy.ps1 -QtDir "C:\Qt\<version>\msvc2022_64" -QtMajorVersion 6 -Force
```

`-QtDir` or `QT_DIR` selects the Qt installation. `-QtMajorVersion 5|6` (or
`QT_MAJOR_VERSION`) forwards `-DQT_MAJOR_VERSION` to CMake. `-Force`
overwrites an existing ZIP artifact.

### Linux (AppImage + ZIP) — x86_64 and aarch64

AppImage is the suitable format for standalone Linux distribution. A single
`.AppImage` file bundles Qt libraries, plugins, QML, translations, and project
files, and runs on most Linux distributions without installation or system Qt
dependencies. The final deployment step also produces a ZIP archive containing
only that platform's AppImage.

#### Required tools

Download the linuxdeploy tools from the
[linuxdeploy GitHub releases](https://github.com/linuxdeploy/linuxdeploy/releases)
for the target architecture:

| File | Purpose |
|------|---------|
| `linuxdeploy-<arch>.AppImage` | Core tool — builds the AppDir and generates the `.AppImage` |
| `linuxdeploy-plugin-qt-<arch>.AppImage` | Qt plugin — detects Qt libs, plugins, QML, translations |

Where `<arch>` is `x86_64` or `aarch64`, matching the target machine's
architecture. Place both in `deploy/` or `dist/` at the project root, then make
them executable:

```bash
chmod +x deploy/linuxdeploy-<arch>.AppImage deploy/linuxdeploy-plugin-qt-<arch>.AppImage
```

`zip` is required for the ZIP artifact (`sudo pacman -S zip` on Arch,
`sudo apt install zip` on Debian/Ubuntu). FUSE is not required because the
script runs linuxdeploy with `APPIMAGE_EXTRACT_AND_RUN=1`.

#### Steps

`scripts/deploy_linux.sh` detects the host architecture via `uname -m` and
produces (default `--format=all`):

1. A standalone AppImage: `dist/qModMaster-v<version>-<arch>.AppImage`
   (where `<arch>` is `x86_64` or `aarch64`).
2. A ZIP archive containing only that AppImage:
   `dist/qModMaster-v<version>-<arch>.zip` with the single entry
   `qModMaster-v<version>-<arch>.AppImage`.

The deployment process:

1. Verifies the linuxdeploy tools match the host architecture.
2. Configures and builds the app in Release mode and installs to `dist/`.
3. Detects the Qt major version linked by the built binary, then selects the
   matching `qmake` (`QMAKE`) and Qt library/plugin paths.
4. Copies runtime project files (`ManModbus/`, `qModMaster.ini`) into
   `dist/bin/`.
5. Creates an AppDir at `dist/qModMaster-<arch>.AppDir/` with the standard
   layout (`usr/bin/`, `usr/lib/`, `usr/share/applications/`,
   `usr/share/icons/hicolor/...`).
6. Runs linuxdeploy with `--plugin qt`, the desktop file, the icon, and
   `EXTRA_PLATFORM_PLUGINS=libqoffscreen.so;libqminimal.so` when available.
7. Moves the output to `dist/qModMaster-v<version>-<arch>.AppImage`, makes it
   executable, and verifies its ELF architecture.
8. Creates the ZIP containing only that AppImage and verifies the archive
   contains exactly one entry.

Run on each target architecture (no cross-compilation):

```bash
.kilo/skills/qt-deploy/scripts/deploy_linux.sh
# or explicitly:
.kilo/skills/qt-deploy/scripts/deploy_linux.sh --all
```

Useful options:

```bash
.kilo/skills/qt-deploy/scripts/deploy_linux.sh --appimage
.kilo/skills/qt-deploy/scripts/deploy_linux.sh --zip
.kilo/skills/qt-deploy/scripts/deploy_linux.sh --qt-dir /path/to/Qt --qt-version 6 --force
```

`--qt-version` forces Qt 5 or Qt 6 for CMake and the deploy tools. Without it,
CMake's AUTO selection (prefer Qt 6, fall back to Qt 5) is used and verified
against the linked binary.

The AppImage is self-contained: it does not require Qt to be installed on the
target system. On the target machine:

```bash
chmod +x qModMaster-v<version>-<arch>.AppImage
./qModMaster-v<version>-<arch>.AppImage
```

Note: serial port access (`/dev/ttyS0`) requires the user to be in the
`dialout` group on the target machine.

#### Platform-specific output summary

| Platform | Architecture | Command | Artifacts produced |
|----------|--------------|---------|--------------------|
| Linux | x86_64 | `deploy_linux.sh` (or `--all`) | `qModMaster-v<version>-x86_64.AppImage` and `qModMaster-v<version>-x86_64.zip` (ZIP contains only that AppImage) |
| Linux | aarch64 | `deploy_linux.sh` (or `--all`) | `qModMaster-v<version>-aarch64.AppImage` and `qModMaster-v<version>-aarch64.zip` (ZIP contains only that AppImage) |
| Windows | x86_64 (win64) | `deploy.ps1` | `qModMaster-v<version>-win64.zip` only |

Windows produces no AppImage; Linux produces no installer. Each Linux ZIP
contains only its own platform's AppImage. Build separately on each target
architecture.

## Instructions

### Step 1: CMake Integration

Ensure `CMakeLists.txt` contains the deployment block (see
`references/cmake-deploy.cmake`):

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
```

The reference handles Qt 6.5+ (`OUTPUT_SCRIPT`), Qt 6.3–6.4
(`FILENAME_VARIABLE`), and Qt 5 (manual deployment).

### Step 2: Configure the Platform

Copy `references/deploy.conf.example` to `deploy.conf` (Linux) or adapt the
values as `deploy.conf.ps1` (Windows) and adjust paths if needed. Command-line
options override both the config file and environment variables.

### Step 3: Run the Platform Script

- Linux x86_64 or aarch64: run `scripts/deploy_linux.sh` on the target machine
  with `linuxdeploy-<arch>.AppImage` and
  `linuxdeploy-plugin-qt-<arch>.AppImage` present in `deploy/` or `dist/`.
- Windows 64-bit: run `scripts/deploy.ps1` (or `scripts/deploy.sh` from
  MSYS2/MinGW/Git Bash) on the target machine with `-QtDir` or `QT_DIR` set.
