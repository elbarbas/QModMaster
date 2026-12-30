---
description: Deploy qModMaster for Linux aarch64 and produce only the AppImage artifact.
---

# Deploy qModMaster - Linux aarch64 (AppImage only)

## Objective

Build and deploy qModMaster as a self-contained Linux aarch64 AppImage and produce exactly one distributable artifact: `dist/qModMaster-v<version>-aarch64.AppImage`. Do not produce a ZIP archive, tar archive, installer, or any other platform artifact.

## Target and artifact contract

- Target platform: Linux on aarch64 (`uname -m` returns `aarch64`; `arm64` is accepted as an alias and normalized to `aarch64`).
- Run natively on the target Linux aarch64 machine. No cross-compilation.
- Project version: parsed at runtime from `project(qModMaster VERSION 1.1.0 LANGUAGES C CXX)` in `CMakeLists.txt`. Current version is `1.1.0`; never hard-code the version.
- Required final artifact: `dist/qModMaster-v<version>-aarch64.AppImage` (currently `dist/qModMaster-v1.1.0-aarch64.AppImage`).
- The AppImage is self-contained: it bundles Qt libraries, plugins, QML, translations, and runtime project files, and requires no system Qt installation on the target machine.
- Intermediate output under `build/` and `dist/` (including `dist/bin/`, `dist/qModMaster-aarch64.AppDir/` during the run, and the desktop/icon helper files in `dist/`) is expected; only the AppImage is a distributable artifact.
- Do not create any ZIP, tar, or installer artifact.

## Prerequisites

Verify these before running; if something is missing, fix it and rerun:

- Linux aarch64 host. Confirm with `uname -m` that the output is `aarch64` or `arm64`.
- CMake >= 3.16 on `PATH` (`cmake --version`).
- A C/C++ toolchain and a native aarch64 Qt development installation matching the build:
  - Qt 5 or Qt 6. CMake defaults to `QT_MAJOR_VERSION=AUTO`, which prefers Qt 6 and falls back to Qt 5.
  - A matching `qmake` must be discoverable: `qmake6`, `qmake5`, `qmake-qt5`, or `qmake` on `PATH`, or explicitly provided through `QT_DIR` (the workflow checks `<QtDir>/bin/qmake6`, `qmake5`, `qmake-qt5`, `qmake`).
  - Matching Qt libraries and plugins must exist for the host; the workflow queries `qmake -query QT_INSTALL_PREFIX`, `QT_INSTALL_LIBS`, and `QT_INSTALL_PLUGINS`.
  - Qt 6.3+ is recommended for `qt_generate_deploy_app_script()`; the project supports Qt 5 and older Qt 6 as well.
- Ninja on `PATH` is optional: used only when configuring a fresh build directory.
- Binutils: `readelf` must be installed (used for ELF architecture verification and Qt version detection). The workflow also accepts `objdump` as a fallback to detect whether the built binary links Qt 5 or Qt 6; if neither is available it fails with `Unable to determine whether the built binary links Qt 5 or Qt 6`.
- linuxdeploy tools matching aarch64, both present in the same directory: `deploy/` (preferred) or `dist/` at the project root:
  - `linuxdeploy-aarch64.AppImage` - builds the AppDir and generates the AppImage.
  - `linuxdeploy-plugin-qt-aarch64.AppImage` - bundles Qt libraries, plugins, QML, and translations.
  - Download the linuxdeploy tools for the target architecture from https://github.com/linuxdeploy/linuxdeploy/releases and place both files in `deploy/` or `dist/`. Make them executable with `chmod +x`; the workflow also does this and verifies their ELF Machine matches aarch64.
- FUSE is not required: linuxdeploy runs with `APPIMAGE_EXTRACT_AND_RUN=1`.
- `zip` is NOT required for this workflow because only the AppImage is produced.
- On Arch Linux, install the base build dependencies and matching Qt base package if missing: `sudo pacman -S --needed base-devel cmake ninja` plus `qt6-base` for Qt 6 (or the Qt 5 packages when building with Qt 5).

Relevant defaults: `PROJECT_NAME="qModMaster"`, `PROJECT_VERSION` parsed from `CMakeLists.txt`, `BUILD_DIR=<root>/build`, `DIST_DIR=<root>/dist`, `DEPLOY_DIR=<root>/deploy`, `SRC_DIR=<root>`, `RUNTIME_FILES=("ManModbus" "qModMaster.ini")`, `DESKTOP_NAME="qModMaster"`, `DESKTOP_GENERIC_NAME="qModMaster"`, `DESKTOP_COMMENT="Qt application"`, `DESKTOP_CATEGORIES="Utility;"`.

Supported environment overrides: `PROJECT_NAME`, `PROJECT_VERSION`, `BUILD_DIR`, `DIST_DIR`, `DEPLOY_DIR`, `SRC_DIR`, `DESKTOP_NAME`, `DESKTOP_GENERIC_NAME`, `DESKTOP_COMMENT`, `DESKTOP_CATEGORIES`, `QT_DIR`, `QT_VERSION`, `FORCE`, `RUNTIME_FILES` (comma-separated).

## Inputs and configuration

- `QT_DIR` (or `<path>` via `--qt-dir <path>`, `--qt-dir=<path>`): explicit Qt installation directory. The workflow prepends `<path>/bin` to `PATH` and passes `-DCMAKE_PREFIX_PATH=<path>` to CMake. If omitted, the workflow locates a matching `qmake` on `PATH` and derives the Qt install prefix from it.
- `QT_VERSION=5|6` (or `--qt-version 5|6`, `--qt-version=5|6`): force the Qt major version for CMake and the deploy tools. Omit to use CMake AUTO selection (prefer Qt 6, fall back to Qt 5), which is verified against the linked binary. If forced and the built binary links a different major version, the workflow fails.
- `FORCE=1` (or `--force`): overwrite an existing final artifact. Omit initially; set only when overwriting is intended.
- `RUNTIME_FILES` (comma-separated): entries are copied from the project root into `dist/bin/` when present.
- If the command is invoked with optional arguments, map them to the corresponding environment variables above before running the deployment block (`--qt-dir <path>` -> `QT_DIR=<path>`, `--qt-version 5|6` -> `QT_VERSION=<version>`, `--force` -> `FORCE=1`). Never allow archive-related arguments; this workflow is always AppImage-only.

## Procedure

Run all commands from the project root (the directory containing `CMakeLists.txt`). This workflow must run on a Linux aarch64 host; if this workspace is checked out on another OS/architecture, execute it only on a native Linux aarch64 machine.

1. Optionally export overrides in the same shell before running the deployment block: `export QT_DIR=/path/to/Qt`, `export QT_VERSION=6`, and/or `export FORCE=1`. Set only the values you need; omit them to use auto-detection and avoid overwriting an existing artifact.

2. Run the self-contained deployment block:

```bash
set -euo pipefail

ROOT_DIR="$PWD"
[[ -f "$ROOT_DIR/CMakeLists.txt" ]] || {
    printf '[deploy] ERROR: run from the project root (CMakeLists.txt not found)\n' >&2
    exit 1
}

log() { printf '[deploy] %s\n' "$*"; }
die() { printf '[deploy] ERROR: %s\n' "$*" >&2; exit 1; }

PROJECT_NAME="${PROJECT_NAME:-qModMaster}"
BUILD_DIR="${BUILD_DIR:-$ROOT_DIR/build}"
DIST_DIR="${DIST_DIR:-$ROOT_DIR/dist}"
DEPLOY_DIR="${DEPLOY_DIR:-$ROOT_DIR/deploy}"
SRC_DIR="${SRC_DIR:-$ROOT_DIR}"
QT_DIR="${QT_DIR:-}"
QT_VERSION="${QT_VERSION:-}"
FORCE="${FORCE:-0}"
DESKTOP_NAME="${DESKTOP_NAME:-$PROJECT_NAME}"
DESKTOP_GENERIC_NAME="${DESKTOP_GENERIC_NAME:-$PROJECT_NAME}"
DESKTOP_COMMENT="${DESKTOP_COMMENT:-Qt application}"
DESKTOP_CATEGORIES="${DESKTOP_CATEGORIES:-Utility;}"

[[ "$BUILD_DIR" == /* ]] || BUILD_DIR="$ROOT_DIR/$BUILD_DIR"
[[ "$DIST_DIR" == /* ]] || DIST_DIR="$ROOT_DIR/$DIST_DIR"
[[ "$DEPLOY_DIR" == /* ]] || DEPLOY_DIR="$ROOT_DIR/$DEPLOY_DIR"
[[ "$SRC_DIR" == /* ]] || SRC_DIR="$ROOT_DIR/$SRC_DIR"
if [[ -n "$QT_DIR" && "$QT_DIR" != /* ]]; then
    QT_DIR="$ROOT_DIR/$QT_DIR"
fi

case "$FORCE" in
    0|false|False|FALSE|no|No|NO|"") FORCE=0 ;;
    *) FORCE=1 ;;
esac

if [[ -n "${RUNTIME_FILES:-}" ]]; then
    RUNTIME_FILES_ENV="$RUNTIME_FILES"
    IFS=',' read -r -a RUNTIME_FILES_ARR <<< "$RUNTIME_FILES_ENV"
else
    RUNTIME_FILES_ARR=("ManModbus" "qModMaster.ini")
fi

if [[ -z "${PROJECT_VERSION:-}" ]]; then
    PROJECT_VERSION="$(sed -n 's/.*project([^)]*VERSION[[:space:]]*\([0-9.]*\).*/\1/p' "$ROOT_DIR/CMakeLists.txt" | head -n1)"
fi
[[ -n "$PROJECT_VERSION" ]] || die "Unable to determine project version from $ROOT_DIR/CMakeLists.txt"

if [[ -n "$QT_VERSION" && "$QT_VERSION" != "5" && "$QT_VERSION" != "6" ]]; then
    die "Invalid QT_VERSION: $QT_VERSION (use 5 or 6)"
fi

HOST_ARCH="$(uname -m)"
case "$HOST_ARCH" in
    aarch64|arm64) DEPLOY_ARCH=aarch64 ;;
    *) die "Unsupported architecture: $HOST_ARCH (deploy-linux-aarch64 must run on Linux aarch64)" ;;
esac

APP_DIR="$DIST_DIR/${PROJECT_NAME}-${DEPLOY_ARCH}.AppDir"
APPIMAGE_OUT="$DIST_DIR/${PROJECT_NAME}-v${PROJECT_VERSION}-${DEPLOY_ARCH}.AppImage"

require_tool() {
    command -v "$1" >/dev/null 2>&1 || die "Required tool not found: $1 ($2)"
}

find_qmake() {
    local requested="${1:-}"
    local candidates=()
    local c tool ver major

    if [[ -n "$QT_DIR" ]]; then
        case "$requested" in
            6) candidates+=("$QT_DIR/bin/qmake6" "$QT_DIR/bin/qmake") ;;
            5) candidates+=("$QT_DIR/bin/qmake5" "$QT_DIR/bin/qmake-qt5" "$QT_DIR/bin/qmake") ;;
            *) candidates+=("$QT_DIR/bin/qmake6" "$QT_DIR/bin/qmake5" "$QT_DIR/bin/qmake-qt5" "$QT_DIR/bin/qmake") ;;
        esac
    fi

    case "$requested" in
        6) candidates+=(qmake6 qmake) ;;
        5) candidates+=(qmake5 qmake-qt5 qmake) ;;
        *) candidates+=(qmake6 qmake5 qmake-qt5 qmake) ;;
    esac

    for c in "${candidates[@]}"; do
        if [[ -x "$c" ]]; then
            tool="$c"
        elif command -v "$c" >/dev/null 2>&1; then
            tool="$(command -v "$c")"
        else
            continue
        fi
        ver="$("$tool" -query QT_VERSION 2>/dev/null || true)"
        [[ -n "$ver" ]] || continue
        major="${ver%%.*}"
        if [[ -z "$requested" || "$major" == "$requested" ]]; then
            printf '%s\n' "$tool"
            return 0
        fi
    done
    return 1
}

check_elf_arch() {
    local label="$1"
    local path="$2"
    local machine

    machine="$(LC_ALL=C readelf -h "$path" 2>/dev/null | sed -n 's/^[[:space:]]*Machine:[[:space:]]*//p' | head -n1)"
    [[ -n "$machine" ]] || die "$label: unable to read ELF architecture from $path"

    case "$DEPLOY_ARCH" in
        aarch64) [[ "$machine" == *AArch64* ]] || die "$label architecture mismatch: expected aarch64, got $machine" ;;
        *) die "Unsupported architecture: $DEPLOY_ARCH" ;;
    esac
}

log "Host architecture: $HOST_ARCH (deploy arch: $DEPLOY_ARCH)"
log "Project: $PROJECT_NAME v$PROJECT_VERSION"
log "Format: appimage"

require_tool cmake "CMake >= 3.16"
require_tool readelf "binutils (ELF architecture verification and Qt version detection)"

if [[ "$FORCE" == "0" && -f "$APPIMAGE_OUT" ]]; then
    die "AppImage artifact already exists: $APPIMAGE_OUT (set FORCE=1 to overwrite)"
fi

[[ -z "$QT_DIR" || -d "$QT_DIR" ]] || die "QT_DIR does not exist: $QT_DIR"
if [[ -n "$QT_DIR" ]]; then
    export PATH="$QT_DIR/bin:$PATH"
fi

QMAKE_BIN="$(find_qmake "$QT_VERSION" || true)"
[[ -n "$QMAKE_BIN" ]] || die "qmake not found for Qt ${QT_VERSION:-AUTO}; install matching Qt or set QT_DIR"

QT_VERSION_FULL="$("$QMAKE_BIN" -query QT_VERSION 2>/dev/null || true)"
if [[ -n "$QT_DIR" ]]; then
    QT_INSTALL_DIR="$QT_DIR"
else
    QT_INSTALL_DIR="$("$QMAKE_BIN" -query QT_INSTALL_PREFIX 2>/dev/null || true)"
fi
if [[ "$QT_INSTALL_DIR" == "Unknown" ]]; then
    QT_INSTALL_DIR=""
fi
if [[ -n "$QT_VERSION" ]]; then
    log "Using Qt $QT_VERSION toolchain ($QMAKE_BIN)"
else
    log "Using Qt AUTO toolchain (prefers Qt 6, falls back to Qt 5; $QMAKE_BIN)"
fi
if [[ -n "$QT_INSTALL_DIR" ]]; then log "Qt install dir: $QT_INSTALL_DIR"; fi
if [[ -n "$QT_VERSION_FULL" ]]; then log "Qt version: $QT_VERSION_FULL"; fi

LINUXDEPLOY=""
LINUXDEPLOY_QT=""
for cand_dir in "$DEPLOY_DIR" "$DIST_DIR"; do
    if [[ -f "$cand_dir/linuxdeploy-${DEPLOY_ARCH}.AppImage" && \
          -f "$cand_dir/linuxdeploy-plugin-qt-${DEPLOY_ARCH}.AppImage" ]]; then
        LINUXDEPLOY="$cand_dir/linuxdeploy-${DEPLOY_ARCH}.AppImage"
        LINUXDEPLOY_QT="$cand_dir/linuxdeploy-plugin-qt-${DEPLOY_ARCH}.AppImage"
        break
    fi
done
if [[ -z "$LINUXDEPLOY" ]]; then
    if [[ ! -f "$DEPLOY_DIR/linuxdeploy-${DEPLOY_ARCH}.AppImage" && \
          ! -f "$DIST_DIR/linuxdeploy-${DEPLOY_ARCH}.AppImage" ]]; then
        die "linuxdeploy-${DEPLOY_ARCH}.AppImage not found in deploy/ or dist/"
    fi
    if [[ ! -f "$DEPLOY_DIR/linuxdeploy-plugin-qt-${DEPLOY_ARCH}.AppImage" && \
          ! -f "$DIST_DIR/linuxdeploy-plugin-qt-${DEPLOY_ARCH}.AppImage" ]]; then
        die "linuxdeploy-plugin-qt-${DEPLOY_ARCH}.AppImage not found in deploy/ or dist/"
    fi
    die "Place linuxdeploy-${DEPLOY_ARCH}.AppImage and linuxdeploy-plugin-qt-${DEPLOY_ARCH}.AppImage in the same directory (deploy/ or dist/)"
fi

chmod +x "$LINUXDEPLOY" "$LINUXDEPLOY_QT" 2>/dev/null || true
check_elf_arch "linuxdeploy tool" "$LINUXDEPLOY"
check_elf_arch "linuxdeploy Qt plugin" "$LINUXDEPLOY_QT"

TMP_ROOT="$(mktemp -d)"
cleanup() {
    rm -rf "$TMP_ROOT"
    rm -rf "$APP_DIR"
}
trap cleanup EXIT

log "Configuring and building in Release mode (install prefix: $DIST_DIR)"
mkdir -p "$DIST_DIR"

CMAKE_QT_ARGS=()
if [[ -n "$QT_DIR" ]]; then
    CMAKE_QT_ARGS+=(-DCMAKE_PREFIX_PATH="$QT_DIR")
elif [[ -n "$QT_INSTALL_DIR" ]]; then
    CMAKE_QT_ARGS+=(-DCMAKE_PREFIX_PATH="$QT_INSTALL_DIR")
fi
if [[ -n "$QT_VERSION" ]]; then
    CMAKE_QT_ARGS+=(-DQT_MAJOR_VERSION="$QT_VERSION")
fi

CMAKE_BUILD_ARGS=(
    -S "$SRC_DIR"
    -B "$BUILD_DIR"
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_INSTALL_PREFIX="$DIST_DIR"
    -DBUILD_TESTING=OFF
)
if (( ${#CMAKE_QT_ARGS[@]} > 0 )); then
    CMAKE_BUILD_ARGS+=("${CMAKE_QT_ARGS[@]}")
fi
if [[ ! -f "$BUILD_DIR/CMakeCache.txt" ]] && command -v ninja >/dev/null 2>&1; then
    CMAKE_BUILD_ARGS+=(-G Ninja)
fi

cmake "${CMAKE_BUILD_ARGS[@]}"
cmake --build "$BUILD_DIR" --config Release
log "Build complete."
log "Installing to $DIST_DIR/"
cmake --install "$BUILD_DIR" --prefix "$DIST_DIR"

BINARY_PATH="$DIST_DIR/bin/$PROJECT_NAME"
[[ -x "$BINARY_PATH" ]] || die "Installed binary not found: $BINARY_PATH"
check_elf_arch "built binary" "$BINARY_PATH"

SELECTED_QT_MAJOR=""
NEEDED_LIBS="$(readelf -d "$BINARY_PATH" 2>/dev/null || true)"
if [[ "$NEEDED_LIBS" == *libQt6Core.so* ]]; then
    SELECTED_QT_MAJOR="6"
elif [[ "$NEEDED_LIBS" == *libQt5Core.so* ]]; then
    SELECTED_QT_MAJOR="5"
fi
if [[ -z "$SELECTED_QT_MAJOR" ]] && command -v objdump >/dev/null 2>&1; then
    NEEDED_LIBS="$(objdump -p "$BINARY_PATH" 2>/dev/null || true)"
    if [[ "$NEEDED_LIBS" == *libQt6Core.so* ]]; then
        SELECTED_QT_MAJOR="6"
    elif [[ "$NEEDED_LIBS" == *libQt5Core.so* ]]; then
        SELECTED_QT_MAJOR="5"
    fi
fi

[[ -n "$SELECTED_QT_MAJOR" ]] || die "Unable to determine whether the built binary links Qt 5 or Qt 6"
if [[ -n "$QT_VERSION" && "$QT_VERSION" != "$SELECTED_QT_MAJOR" ]]; then
    die "Requested Qt $QT_VERSION, but the built binary links Qt $SELECTED_QT_MAJOR"
fi
QT_VERSION="$SELECTED_QT_MAJOR"

QMAKE_BIN="$(find_qmake "$QT_VERSION" || true)"
[[ -n "$QMAKE_BIN" ]] || die "Unable to find qmake for Qt $QT_VERSION"
export QMAKE="$QMAKE_BIN"

QT_INSTALL_DIR="$("$QMAKE_BIN" -query QT_INSTALL_PREFIX 2>/dev/null || true)"
if [[ -z "$QT_INSTALL_DIR" || "$QT_INSTALL_DIR" == "Unknown" ]]; then
    QT_INSTALL_DIR="${QT_DIR:-}"
fi

QT_LIBS="$("$QMAKE_BIN" -query QT_INSTALL_LIBS 2>/dev/null || true)"
if [[ -z "$QT_LIBS" || "$QT_LIBS" == "Unknown" ]]; then
    QT_LIBS="$QT_INSTALL_DIR/lib"
fi
if [[ -n "$QT_LIBS" && -d "$QT_LIBS" ]]; then
    export LD_LIBRARY_PATH="$QT_LIBS${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi

QT_PLUGIN_DIR="$("$QMAKE_BIN" -query QT_INSTALL_PLUGINS 2>/dev/null || true)"
if [[ -z "$QT_PLUGIN_DIR" || "$QT_PLUGIN_DIR" == "Unknown" ]]; then
    if [[ -n "$QT_INSTALL_DIR" && -d "$QT_INSTALL_DIR/plugins" ]]; then
        QT_PLUGIN_DIR="$QT_INSTALL_DIR/plugins"
    else
        QT_PLUGIN_DIR=""
    fi
fi

log "Using Qt $QT_VERSION (qmake: $QMAKE_BIN)"

EXTRA_PLATFORM_PLUGINS_LIST=""
if [[ -n "$QT_PLUGIN_DIR" && -d "$QT_PLUGIN_DIR/platforms" ]]; then
    for plugin in libqoffscreen.so libqminimal.so; do
        if [[ -f "$QT_PLUGIN_DIR/platforms/$plugin" ]]; then
            if [[ -n "$EXTRA_PLATFORM_PLUGINS_LIST" ]]; then
                EXTRA_PLATFORM_PLUGINS_LIST+=";"
            fi
            EXTRA_PLATFORM_PLUGINS_LIST+="$plugin"
        fi
    done
fi
if [[ -n "$EXTRA_PLATFORM_PLUGINS_LIST" ]]; then
    export EXTRA_PLATFORM_PLUGINS="$EXTRA_PLATFORM_PLUGINS_LIST"
    log "Bundling extra Qt platform plugin(s): $EXTRA_PLATFORM_PLUGINS"
fi

log "Copying runtime project files into $DIST_DIR/bin/"
for f in "${RUNTIME_FILES_ARR[@]}"; do
    [[ -n "$f" ]] || continue
    src="$SRC_DIR/$f"
    if [[ -e "$src" ]]; then
        dest="$DIST_DIR/bin/$(basename "$f")"
        rm -rf "$dest"
        cp -r "$src" "$DIST_DIR/bin/"
        log "  copied $f"
    else
        log "  (skip, not found) $f"
    fi
done

log "Building AppImage with linuxdeploy (arch: $DEPLOY_ARCH)"

rm -rf "$APP_DIR"
mkdir -p \
    "$APP_DIR/usr/bin" \
    "$APP_DIR/usr/lib" \
    "$APP_DIR/usr/share/applications" \
    "$APP_DIR/usr/share/icons/hicolor/24x24/apps"

cp -r "$DIST_DIR/bin/." "$APP_DIR/usr/bin/"

DESKTOP_FILE="$DIST_DIR/${PROJECT_NAME}.desktop"
ICON_FILE="$DIST_DIR/${PROJECT_NAME}.png"

cat > "$DESKTOP_FILE" <<EOF
[Desktop Entry]
Type=Application
Name=${DESKTOP_NAME}
GenericName=${DESKTOP_GENERIC_NAME}
Comment=${DESKTOP_COMMENT}
Exec=${PROJECT_NAME}
Icon=${PROJECT_NAME}
Terminal=false
Categories=${DESKTOP_CATEGORIES}
EOF

cp "$DESKTOP_FILE" "$APP_DIR/usr/share/applications/${PROJECT_NAME}.desktop"

ICON_SRC=""
for cand in \
    "$SRC_DIR/icons/connect-24.png" \
    "$SRC_DIR/icons/ethernet-port-16.png" \
    "$SRC_DIR/icons/plug-connect-16.png"; do
    if [[ -f "$cand" ]]; then
        ICON_SRC="$cand"
        break
    fi
done

if [[ -n "$ICON_SRC" ]]; then
    cp "$ICON_SRC" "$ICON_FILE"
    cp "$ICON_FILE" "$APP_DIR/usr/share/icons/hicolor/24x24/apps/${PROJECT_NAME}.png"
    log "  icon: $ICON_SRC -> hicolor/24x24/apps/${PROJECT_NAME}.png"
else
    log "  (no icon found, proceeding without icon)"
    ICON_FILE=""
fi

LINUXDEPLOY_ARGS=(
    --appdir "$APP_DIR"
    --output appimage
    --plugin qt
    --desktop-file "$APP_DIR/usr/share/applications/${PROJECT_NAME}.desktop"
)
if [[ -n "$ICON_FILE" && -f "$APP_DIR/usr/share/icons/hicolor/24x24/apps/${PROJECT_NAME}.png" ]]; then
    LINUXDEPLOY_ARGS+=(--icon-file "$APP_DIR/usr/share/icons/hicolor/24x24/apps/${PROJECT_NAME}.png")
fi

LOCAL_WD="$TMP_ROOT/appimage-build"
mkdir -p "$LOCAL_WD"

log "Running linuxdeploy with plugin qt..."
if ! ( cd "$LOCAL_WD" && APPIMAGE_EXTRACT_AND_RUN=1 "$LINUXDEPLOY" "${LINUXDEPLOY_ARGS[@]}" ); then
    die "linuxdeploy failed. If FUSE is unavailable, ensure the AppImage runtime supports APPIMAGE_EXTRACT_AND_RUN."
fi

found=""
for candidate in "$LOCAL_WD"/*.AppImage "$APP_DIR"/*.AppImage; do
    if [[ -f "$candidate" ]]; then
        found="$candidate"
        break
    fi
done

[[ -n "$found" ]] || die "AppImage was not produced (looked in $LOCAL_WD and $APP_DIR)"
check_elf_arch "generated AppImage" "$found"
mv -f "$found" "$APPIMAGE_OUT"
chmod +x "$APPIMAGE_OUT"
rm -rf "$APP_DIR"

log "AppImage created: $APPIMAGE_OUT"
log "Size: $(du -h "$APPIMAGE_OUT" | cut -f1)"
log "Done. Artifacts in $DIST_DIR/"
```

3. Wait for the deployment block to finish and inspect the exit code and output. The run succeeded only if the process exits with code 0 and the final line is `[deploy] Done. Artifacts in <root>/dist/`.

4. The deployment block performs these steps in order:
   1. Validates the host architecture (`aarch64`) and required tools (`cmake`, `readelf`).
   2. Locates a matching `qmake` and resolves the Qt installation prefix.
   3. Verifies the linuxdeploy tools exist and their ELF Machine matches aarch64.
   4. Configures and builds `qModMaster` in Release mode into `build/` with `-DCMAKE_BUILD_TYPE=Release`, `-DBUILD_TESTING=OFF`, install prefix `dist/`, generator `Ninja` for a fresh build directory, and the Qt prefix from `QT_DIR` or `qmake`, then installs to `dist/`.
   5. Detects which Qt major version the built `dist/bin/qModMaster` links using `readelf`, falling back to `objdump`, selects the matching `qmake`, and resolves Qt library and plugin paths. It also sets `EXTRA_PLATFORM_PLUGINS=libqoffscreen.so;libqminimal.so` when those plugins exist.
   6. Copies runtime project files (`ManModbus/`, `qModMaster.ini`) from the project root into `dist/bin/` when present.
   7. Creates the AppDir at `dist/qModMaster-aarch64.AppDir/` with the standard layout (`usr/bin/`, `usr/lib/`, `usr/share/applications/`, `usr/share/icons/hicolor/24x24/apps/`).
   8. Runs linuxdeploy with `--plugin qt`, the desktop file, and the icon (when found), with `APPIMAGE_EXTRACT_AND_RUN=1`.
   9. Moves the produced AppImage to `dist/qModMaster-v<version>-aarch64.AppImage`, makes it executable, verifies its ELF architecture (`Machine` must contain `AArch64`), and removes the AppDir.
   10. Does not run any ZIP step; no `.zip` is created or modified.

5. Do not run any ZIP packaging step, do not run the Windows deployment workflow, and do not create archive artifacts of any kind.

## Verification (must pass)

Run this in the project root after the deployment block exits:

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

- The verification commands derive `<version>` from `CMakeLists.txt` (currently `1.1.0`). If `PROJECT_VERSION` was explicitly overridden via the environment, substitute that configured version in the AppImage path.
- The deployment block exited with code 0.
- The log contains a host architecture line with `deploy arch: aarch64`, `Format: appimage`, `AppImage created:`, and the final `Done. Artifacts in` line.
- The workflow did not create or modify any `.zip` file. On a clean workspace, also confirm `test ! -f "dist/qModMaster-v${VERSION}-aarch64.zip"`. A pre-existing ZIP from an earlier run is not output of this workflow and should not be deleted unless the user asks.
- The AppImage exists at `dist/qModMaster-v<version>-aarch64.AppImage`, is non-empty, is executable, and its ELF `Machine` contains `AArch64`.
- No linuxdeploy architecture mismatch errors occurred.

## Error handling

- `AppImage artifact already exists: ... (set FORCE=1 to overwrite)`: rerun with `FORCE=1` only if overwriting is intended; otherwise move or remove the old artifact.
- `linuxdeploy-aarch64.AppImage not found in deploy/ or dist/` or `linuxdeploy-plugin-qt-aarch64.AppImage not found in deploy/ or dist/`: download/place both aarch64 tools in the same directory (`deploy/` or `dist/`), run `chmod +x` on them, and rerun.
- `architecture mismatch: expected aarch64, got ...` (linuxdeploy tool, built binary, or generated AppImage): a tool, Qt installation, or compiler target is not aarch64. Replace it with the native aarch64 equivalent; never cross-compile.
- `qmake not found for Qt AUTO` or `qmake not found for Qt <5|6>`: install the matching aarch64 Qt development tooling, add its `qmake` to `PATH`, or set `QT_DIR` to the Qt installation directory; optionally set `QT_VERSION=5|6`.
- `Unable to determine whether the built binary links Qt 5 or Qt 6`: ensure `readelf` (binutils) is installed and that `dist/bin/qModMaster` exists (the build/install step must succeed), then rerun.
- `Requested Qt <x>, but the built binary links Qt <y>`: unset `QT_VERSION`, or fix `QT_DIR`/installed Qt so the configured Qt major matches the built binary; rerun (set `FORCE=1` if an old artifact exists).
- `Unsupported architecture: ...`: the workflow is running on a non-aarch64 host; run it on a Linux aarch64 machine (use the matching x86_64 workflow for x86_64 hosts).
- CMake configure/build/install failure: verify the compiler toolchain, CMake, and aarch64 Qt development packages are installed. If a stale `build/` tree was created with a different Qt or generator, remove/rename `build/` (or set `BUILD_DIR` to a fresh path) only if appropriate, then rerun; set `FORCE=1` if an artifact already exists.
- `linuxdeploy failed` or `AppImage was not produced`: inspect the linuxdeploy output; confirm the aarch64 tools are in the same directory and Qt plugins are present, and that the Qt major version matches. FUSE is not required because the workflow sets `APPIMAGE_EXTRACT_AND_RUN=1`. Do not hand-craft an AppImage as a workaround.
- Never work around failures by creating a ZIP or other archive.

## Constraints

- Do not modify application source, `CMakeLists.txt`, or build configuration unless the user explicitly requests it; report blockers instead.
- Produce only the Linux aarch64 AppImage from this workflow. Do not create ZIP, tar, installer, or other archive artifacts.
- Run only on a native Linux aarch64 host; do not cross-compile.
- Do not skip or fake validation; every acceptance criterion above must pass before reporting success.

## Reporting

On success, report: target platform (`Linux aarch64`), Qt version/major used (from the log), the exact AppImage artifact path, size, and ELF `Machine` architecture, and confirmation that this AppImage-only workflow completed and no ZIP was created.

On failure, report the failing step, the exact error output, and the corrective action needed. Do not claim success unless every verification check above passes.
