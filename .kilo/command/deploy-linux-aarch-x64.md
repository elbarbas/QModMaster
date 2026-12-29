---
description: Deploy qModMaster for Linux aarch64 and produce only the AppImage artifact.
---

# Deploy qModMaster - Linux aarch64 (AppImage only)

## Objective

Build and deploy qModMaster as a self-contained Linux aarch64 AppImage and produce exactly one distributable artifact: `dist/qModMaster-v<version>-aarch64.AppImage`. Do not produce a ZIP archive, tar archive, installer, or any other platform artifact.

Authoritative skill: `.kilo/skills/qt-deploy/SKILL.md` (Linux section). This workflow is self-contained; follow the commands and acceptance checks below without needing to read the skill first.

## Target and artifact contract

- Target platform: Linux on aarch64 (`uname -m` returns `aarch64`; `arm64` is accepted as an alias and normalized by the script to deploy arch `aarch64`).
- Run natively on the target Linux aarch64 machine. No cross-compilation.
- Project version: parsed at runtime from `project(qModMaster VERSION 1.1.0 LANGUAGES C CXX)` in `CMakeLists.txt`. Current version is `1.1.0`; never hard-code the version.
- Required final artifact: `dist/qModMaster-v<version>-aarch64.AppImage` (currently `dist/qModMaster-v1.1.0-aarch64.AppImage`).
- The AppImage is self-contained: it bundles Qt libraries, plugins, QML, translations, and runtime project files, and requires no system Qt installation on the target machine.
- Intermediate output under `build/` and `dist/` (including `dist/bin/`, `dist/qModMaster-aarch64.AppDir/` during the run, and the desktop/icon helper files in `dist/`) is expected; only the AppImage is a distributable artifact.
- Do not create a ZIP archive. Do not pass `--zip`, `--all`, or `--format=all|zip`; do not run the script without `--appimage` because its built-in default is `all`, which also produces a ZIP.

## Prerequisites

Verify these before running; if something is missing, fix it and rerun:

- Linux aarch64 host. Confirm with `uname -m` that the output is `aarch64` or `arm64`. The deployment script rejects other architectures.
- CMake >= 3.16 on `PATH` (`cmake --version`).
- A C/C++ toolchain and a native aarch64 Qt development installation matching the build:
  - Qt 5 or Qt 6. CMake defaults to `QT_MAJOR_VERSION=AUTO`, which prefers Qt 6 and falls back to Qt 5.
  - A matching `qmake` must be discoverable: `qmake6`, `qmake5`, `qmake-qt5`, or `qmake` on `PATH`, or explicitly provided through `--qt-dir <QtInstallDir>` (the script checks `<QtDir>/bin/qmake6`, `qmake5`, `qmake-qt5`, `qmake`).
  - Matching Qt libraries and plugins must exist for the host; the script queries `qmake -query QT_INSTALL_PREFIX`, `QT_INSTALL_LIBS`, and `QT_INSTALL_PLUGINS`.
  - Qt 6.3+ is recommended for `qt_generate_deploy_app_script()`; the project supports Qt 5 and older Qt 6 as well.
- Ninja on `PATH` is optional: used only when configuring a fresh build directory.
- Binutils: `readelf` must be installed (used for ELF architecture verification below and preferred by the script). The script also accepts `objdump` as a fallback to detect whether the built binary links Qt 5 or Qt 6; if neither is available it fails with `Unable to determine whether the built binary links Qt 5 or Qt 6`.
- linuxdeploy tools matching aarch64, both present in `deploy/` or `dist/` at the project root (`deploy/` is checked first):
  - `linuxdeploy-aarch64.AppImage` - builds the AppDir and generates the AppImage.
  - `linuxdeploy-plugin-qt-aarch64.AppImage` - bundles Qt libraries, plugins, QML, and translations.
  - Download the linuxdeploy tools for the target architecture from https://github.com/linuxdeploy/linuxdeploy/releases and place both files in `deploy/` or `dist/`. Make them executable with `chmod +x`. The script verifies their ELF Machine matches aarch64 and aborts on mismatch.
- FUSE is not required: the script sets `APPIMAGE_EXTRACT_AND_RUN=1` when invoking linuxdeploy.
- `zip` is NOT required for this workflow because only the AppImage is requested. It is needed only for `--zip` or `--all`, which are forbidden here.
- On Arch Linux, install the base build dependencies and matching Qt base package if missing: `sudo pacman -S --needed base-devel cmake ninja` plus `qt6-base` for Qt 6 (or the Qt 5 packages when building with Qt 5).
- Optional project config `deploy.conf` (bash) in the project root. Do not create it unless the user requests config overrides.

Configuration precedence (lowest to highest): built-in defaults < `deploy.conf` < environment variables < command line.

Relevant defaults from the script: `PROJECT_NAME="qModMaster"`, `PROJECT_VERSION` parsed from `CMakeLists.txt`, `BUILD_DIR=<root>/build`, `DIST_DIR=<root>/dist`, `DEPLOY_DIR=<root>/deploy`, `SRC_DIR=<root>`, `FORMAT="all"`, `RUNTIME_FILES=("ManModbus" "qModMaster.ini")`, `DESKTOP_NAME="qModMaster"`, `DESKTOP_GENERIC_NAME="qModMaster"`, `DESKTOP_COMMENT="Qt application"`, `DESKTOP_CATEGORIES="Utility;"`.

Supported environment variables: `PROJECT_NAME`, `PROJECT_VERSION`, `BUILD_DIR`, `DIST_DIR`, `DEPLOY_DIR`, `SRC_DIR`, `DESKTOP_NAME`, `DESKTOP_GENERIC_NAME`, `DESKTOP_COMMENT`, `DESKTOP_CATEGORIES`, `FORMAT`, `QT_DIR`, `QT_VERSION`, `FORCE`, `RUNTIME_FILES`.

## Inputs and configuration

- `--appimage`: mandatory in every invocation of `deploy_linux.sh`. It sets the output format to AppImage only and overrides `FORMAT` from `deploy.conf` or the environment (command line has highest precedence). Equivalently, `--format=appimage` is accepted, but always use `--appimage`.
- `--qt-dir <path>` or `--qt-dir=<path>` (or env `QT_DIR`): explicit Qt installation directory. The script prepends `<path>/bin` to `PATH` and passes `-DCMAKE_PREFIX_PATH=<path>` to CMake. If omitted, the script locates `qmake` on `PATH` and derives the Qt install prefix from it.
- `--qt-version 5|6` or `--qt-version=5|6` (or env `QT_VERSION`): force the Qt major version for CMake and the deploy tools. Omit to use CMake AUTO selection (prefer Qt 6, fall back to Qt 5), which is verified against the linked binary. If forced and the built binary links a different major version, the script fails.
- `--force` (or env `FORCE=1|true|yes`): overwrite an existing final artifact. Omit initially; add only when overwriting is intended.
- `RUNTIME_FILES`: comma-separated in the environment (or a bash array in `deploy.conf`); entries are copied from the project root into `dist/bin/` when present.
- Invocation arguments (substituted for `$ARGUMENTS` when run as `/deploy-linux-aarch64`): if any Qt path, Qt major version, or force request is supplied, map it to the flags above. Never relax the AppImage-only contract.

## Procedure

Run all commands from the project root (the directory containing `CMakeLists.txt`). This workflow must run on a Linux aarch64 host; if this workspace is checked out on another OS/architecture, execute it only on a native Linux aarch64 machine.

1. Verify the host architecture and required tools:

```bash
HOST_ARCH="$(uname -m)"
case "$HOST_ARCH" in
    aarch64|arm64) ;;
    *) echo "ERROR: deploy-linux-aarch64 must run on Linux aarch64; host is $HOST_ARCH" >&2; exit 1 ;;
esac

command -v cmake >/dev/null 2>&1 || { echo "ERROR: cmake is required (CMake >= 3.16)" >&2; exit 1; }
command -v readelf >/dev/null 2>&1 || {
    echo "ERROR: readelf (binutils) is required for ELF architecture verification and Qt version detection" >&2; exit 1;
}
```

2. Ensure the matching-architecture linuxdeploy tools are present. If they are not, download `linuxdeploy-aarch64.AppImage` and `linuxdeploy-plugin-qt-aarch64.AppImage` for aarch64 from https://github.com/linuxdeploy/linuxdeploy/releases and place both in `deploy/` (preferred) or `dist/`, then make them executable:

```bash
test -f deploy/linuxdeploy-aarch64.AppImage || test -f dist/linuxdeploy-aarch64.AppImage || {
    echo "ERROR: linuxdeploy-aarch64.AppImage not found in deploy/ or dist/" >&2; exit 1;
}
test -f deploy/linuxdeploy-plugin-qt-aarch64.AppImage || test -f dist/linuxdeploy-plugin-qt-aarch64.AppImage || {
    echo "ERROR: linuxdeploy-plugin-qt-aarch64.AppImage not found in deploy/ or dist/" >&2; exit 1;
}
chmod +x deploy/linuxdeploy-aarch64.AppImage deploy/linuxdeploy-plugin-qt-aarch64.AppImage 2>/dev/null || true
```

3. Confirm the Qt toolchain is discoverable: either `qmake6`, `qmake5`, `qmake-qt5`, or `qmake` is on `PATH`, or you will pass `--qt-dir <QtInstallDir>`. The Qt installation must match aarch64 and the compiler toolchain.

4. Run the deployment script with the mandatory `--appimage` flag. Basic invocation:

```bash
bash .kilo/skills/qt-deploy/scripts/deploy_linux.sh --appimage
```

With an explicit Qt installation and optional overrides:

```bash
bash .kilo/skills/qt-deploy/scripts/deploy_linux.sh --appimage --qt-dir /path/to/Qt --qt-version 6 --force
```

Always include `--appimage`. Using `bash ...` avoids relying on the script's executable bit; if the script is executable, `.kilo/skills/qt-deploy/scripts/deploy_linux.sh --appimage` is equivalent.

5. Wait for the command to finish and inspect the exit code and output. The run succeeded only if the process exits with code 0 and the final line is `[deploy] Done. Artifacts in <root>/dist/`.

6. The script performs these steps in order:
   1. Detects the host architecture (`aarch64`) and verifies the linuxdeploy tools match it.
   2. Configures and builds `qModMaster` in Release mode into `build/` (with `-DBUILD_TESTING=OFF`, install prefix `dist/`, generator `Ninja` for a fresh build directory, Qt prefix from `--qt-dir`/`QT_DIR`/`qmake`) and installs to `dist/`.
   3. Detects which Qt major version the built `dist/bin/qModMaster` links using `readelf` or `objdump`, selects the matching `qmake`, and resolves Qt library and plugin paths. It also sets `EXTRA_PLATFORM_PLUGINS=libqoffscreen.so;libqminimal.so` when those plugins exist.
   4. Copies runtime project files (`ManModbus/`, `qModMaster.ini`) from the project root into `dist/bin/` when present.
   5. Creates the AppDir at `dist/qModMaster-aarch64.AppDir/` with the standard layout (`usr/bin/`, `usr/lib/`, `usr/share/applications/`, `usr/share/icons/hicolor/24x24/apps/`).
   6. Runs linuxdeploy with `--plugin qt`, the desktop file, and the icon (when found), with `APPIMAGE_EXTRACT_AND_RUN=1`.
   7. Moves the produced AppImage to `dist/qModMaster-v<version>-aarch64.AppImage`, makes it executable, verifies its ELF architecture (`Machine` must contain `AArch64`), and removes the AppDir.
   8. Because `--appimage` was used, the script skips the ZIP step entirely; no `.zip` is created or modified.

7. Do not run the ZIP step, do not run the Windows deployment script, and do not create archive artifacts of any kind.

## Verification (must pass)

Run this in the project root after the script exits:

```bash
set -euo pipefail
VERSION="$(sed -n 's/.*project([^)]*VERSION[[:space:]]*\([0-9.]*\).*/\1/p' CMakeLists.txt | head -n1)"
APPIMAGE="dist/qModMaster-v${VERSION}-aarch64.AppImage"

test -f "$APPIMAGE"
test -s "$APPIMAGE"
test -x "$APPIMAGE"

MACHINE="$(readelf -h "$APPIMAGE" | sed -n 's/^[[:space:]]*Machine:[[:space:]]*//p' | head -n1)"
case "$MACHINE" in
    *AArch64*) ;;
    *) echo "ERROR: unexpected AppImage architecture: $MACHINE" >&2; exit 1 ;;
esac

printf 'Version: %s\nArtifact: %s\nSize: %s\nMachine: %s\n' \
    "$VERSION" "$APPIMAGE" "$(du -h "$APPIMAGE" | cut -f1)" "$MACHINE"
```

Acceptance criteria:

- The verification commands derive `<version>` from `CMakeLists.txt` (currently `1.1.0`). If `PROJECT_VERSION` was explicitly overridden via `deploy.conf` or the environment, substitute that configured version in the AppImage path.
- The deployment command exited with code 0.
- The log contains a host architecture line with `deploy arch: aarch64`, `Format(s): appimage`, `AppImage created:`, and the final `Done. Artifacts in` line.
- The log does not contain `Creating ZIP package`; this run must not create or modify any `.zip` file. On a clean workspace, also confirm `test ! -f "dist/qModMaster-v${VERSION}-aarch64.zip"`. A pre-existing ZIP from an earlier run is not output of this workflow and should not be deleted unless the user asks.
- The AppImage exists at `dist/qModMaster-v<version>-aarch64.AppImage`, is non-empty, is executable, and its ELF `Machine` contains `AArch64`.
- No linuxdeploy architecture mismatch errors occurred, and no `--zip`/`--all`/`--format=zip|all` flag was used.

## Error handling

- `AppImage artifact already exists: ... (use --force to overwrite)`: rerun with `--force` only if overwriting is intended; otherwise move or remove the old artifact.
- `linuxdeploy-aarch64.AppImage not found in deploy/ or dist/` or `linuxdeploy-plugin-qt-aarch64.AppImage not found`: download/place both aarch64 tools in `deploy/` or `dist/`, run `chmod +x` on them, and rerun.
- `architecture mismatch: expected aarch64, got ...` (linuxdeploy tool, built binary, or generated AppImage): a tool, Qt installation, or compiler target is not aarch64. Replace it with the native aarch64 equivalent; never cross-compile.
- `qmake not found for Qt AUTO` or `Unable to find qmake for Qt ...`: install the matching aarch64 Qt development tooling, add its `qmake` to `PATH`, or pass `--qt-dir <QtInstallDir>`; optionally pass `--qt-version 5|6`.
- `Unable to determine whether the built binary links Qt 5 or Qt 6`: ensure `readelf` (binutils) is installed and that `dist/bin/qModMaster` exists (the build/install step must succeed), then rerun.
- `Requested Qt <x>, but the built binary links Qt <y>`: remove the forced `--qt-version`, or fix `--qt-dir`/installed Qt so the configured Qt major matches the built binary; rerun (add `--force` if an old artifact exists).
- `Unsupported architecture: ...`: the workflow is running on a non-aarch64 host; run it on a Linux aarch64 machine (use the matching x86_64 workflow for x86_64 hosts).
- CMake configure/build/install failure: verify the compiler toolchain, CMake, and aarch64 Qt development packages are installed. If a stale `build/` tree was created with a different Qt or generator, remove/rename `build/` (or set `BUILD_DIR` to a fresh path) only if appropriate, then rerun; use `--force` if an artifact already exists.
- `linuxdeploy failed` or `AppImage was not produced`: inspect the linuxdeploy output; confirm the aarch64 tools and Qt plugins are present and that the Qt major version matches. FUSE is not required because the script sets `APPIMAGE_EXTRACT_AND_RUN=1`. Do not hand-craft an AppImage as a workaround.
- Never work around failures by running with `--zip` or `--all`, or by creating a ZIP or other archive.

## Constraints

- Do not modify application source, `CMakeLists.txt`, or `.kilo/skills/qt-deploy/scripts/*` unless the user explicitly requests it; report blockers instead.
- Produce only the Linux aarch64 AppImage from this workflow. Do not create ZIP, tar, installer, or other archive artifacts, and do not pass `--zip` or `--all`.
- Run only on a native Linux aarch64 host; do not cross-compile.
- Do not skip or fake validation; every acceptance criterion above must pass before reporting success.

## Reporting

On success, report: target platform (`Linux aarch64`), Qt version/major used (from the script log), the exact AppImage artifact path, size, and ELF `Machine` architecture, and confirmation that `--appimage` was used and no ZIP was created.

On failure, report the failing step, the exact error output, and the corrective action needed. Do not claim success unless every verification check above passes.
