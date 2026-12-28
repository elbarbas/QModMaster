#!/usr/bin/env bash
#
# deploy_linux.sh — Linux deployment for Qt 5/6 C++/QML applications (CMake).
#
# Produces standalone artifacts for the host architecture (x86_64 or aarch64).
# Run on the target machine; no cross-compilation.
#
# Supported formats:
#   appimage  — linuxdeploy AppImage (self-contained, no system Qt needed)
#   zip       — ZIP archive containing only the generated AppImage
#   all       — AppImage + ZIP containing only that AppImage (default)
#
# Usage:
#   ./deploy_linux.sh                          # default: all (AppImage + ZIP)
#   ./deploy_linux.sh --format=all
#   ./deploy_linux.sh --appimage               # AppImage only
#   ./deploy_linux.sh --zip                    # AppImage + ZIP
#   ./deploy_linux.sh --qt-dir /path/to/Qt     # explicit Qt installation
#   ./deploy_linux.sh --qt-version 6           # force Qt major version
#
# Configuration precedence (lowest to highest):
#   built-in defaults < deploy.conf < environment variables < command line
#
set -euo pipefail

#-----------------------------------------------------------------------------
# Locate project root and source project-specific deploy config if present
#-----------------------------------------------------------------------------
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if git -C "${SCRIPT_DIR}" rev-parse --show-toplevel >/dev/null 2>&1; then
    ROOT_DIR="$(git -C "${SCRIPT_DIR}" rev-parse --show-toplevel)"
else
    ROOT_DIR="$(cd "${SCRIPT_DIR}/../../../.." && pwd)"
fi

log() { printf '[deploy] %s\n' "$*"; }
die() { printf '[deploy] ERROR: %s\n' "$*" >&2; exit 1; }

#-----------------------------------------------------------------------------
# Built-in defaults (lowest precedence)
#-----------------------------------------------------------------------------
PROJECT_NAME="qModMaster"
PROJECT_VERSION=""
BUILD_DIR="${ROOT_DIR}/build"
DIST_DIR="${ROOT_DIR}/dist"
DEPLOY_DIR="${ROOT_DIR}/deploy"
SRC_DIR="${ROOT_DIR}"

FORMAT="all"
QT_DIR=""
QT_VERSION=""
FORCE="0"

DESKTOP_NAME=""
DESKTOP_GENERIC_NAME=""
DESKTOP_COMMENT="Qt application"
DESKTOP_CATEGORIES="Utility;"

#-----------------------------------------------------------------------------
# Capture environment overrides before sourcing deploy.conf so that the
# documented precedence (defaults < deploy.conf < env < CLI) is respected.
#-----------------------------------------------------------------------------
ENV_PROJECT_NAME="${PROJECT_NAME-}"
ENV_PROJECT_VERSION="${PROJECT_VERSION-}"
ENV_BUILD_DIR="${BUILD_DIR-}"
ENV_DIST_DIR="${DIST_DIR-}"
ENV_DEPLOY_DIR="${DEPLOY_DIR-}"
ENV_SRC_DIR="${SRC_DIR-}"
ENV_DESKTOP_NAME="${DESKTOP_NAME-}"
ENV_DESKTOP_GENERIC_NAME="${DESKTOP_GENERIC_NAME-}"
ENV_DESKTOP_COMMENT="${DESKTOP_COMMENT-}"
ENV_DESKTOP_CATEGORIES="${DESKTOP_CATEGORIES-}"
ENV_FORMAT="${FORMAT-}"
ENV_QT_DIR="${QT_DIR-}"
ENV_QT_VERSION="${QT_VERSION-}"
ENV_FORCE="${FORCE-}"
ENV_RUNTIME_FILES="${RUNTIME_FILES-}"

CONFIG_FILE="${ROOT_DIR}/deploy.conf"
if [[ -f "${CONFIG_FILE}" ]]; then
    # shellcheck source=/dev/null
    source "${CONFIG_FILE}"
fi

#-----------------------------------------------------------------------------
# Apply environment overrides (deploy.conf < environment)
#-----------------------------------------------------------------------------
if [[ -n "${ENV_PROJECT_NAME}" ]]; then PROJECT_NAME="${ENV_PROJECT_NAME}"; fi
if [[ -n "${ENV_PROJECT_VERSION}" ]]; then PROJECT_VERSION="${ENV_PROJECT_VERSION}"; fi
if [[ -n "${ENV_BUILD_DIR}" ]]; then BUILD_DIR="${ENV_BUILD_DIR}"; fi
if [[ -n "${ENV_DIST_DIR}" ]]; then DIST_DIR="${ENV_DIST_DIR}"; fi
if [[ -n "${ENV_DEPLOY_DIR}" ]]; then DEPLOY_DIR="${ENV_DEPLOY_DIR}"; fi
if [[ -n "${ENV_SRC_DIR}" ]]; then SRC_DIR="${ENV_SRC_DIR}"; fi
if [[ -n "${ENV_DESKTOP_NAME}" ]]; then DESKTOP_NAME="${ENV_DESKTOP_NAME}"; fi
if [[ -n "${ENV_DESKTOP_GENERIC_NAME}" ]]; then DESKTOP_GENERIC_NAME="${ENV_DESKTOP_GENERIC_NAME}"; fi
if [[ -n "${ENV_DESKTOP_COMMENT}" ]]; then DESKTOP_COMMENT="${ENV_DESKTOP_COMMENT}"; fi
if [[ -n "${ENV_DESKTOP_CATEGORIES}" ]]; then DESKTOP_CATEGORIES="${ENV_DESKTOP_CATEGORIES}"; fi
if [[ -n "${ENV_FORMAT}" ]]; then FORMAT="${ENV_FORMAT}"; fi
if [[ -n "${ENV_QT_DIR}" ]]; then QT_DIR="${ENV_QT_DIR}"; fi
if [[ -n "${ENV_QT_VERSION}" ]]; then QT_VERSION="${ENV_QT_VERSION}"; fi
if [[ -n "${ENV_FORCE}" ]]; then FORCE="${ENV_FORCE}"; fi

# Normalize FORCE to 0/1
case "${FORCE}" in
    0|false|False|FALSE|no|No|NO|"") FORCE=0 ;;
    *) FORCE=1 ;;
esac

# Runtime files: comma-separated environment variable > deploy.conf > defaults.
if [[ -n "${ENV_RUNTIME_FILES}" ]]; then
    IFS=',' read -r -a RUNTIME_FILES <<< "${ENV_RUNTIME_FILES}"
fi
if ! declare -p RUNTIME_FILES >/dev/null 2>&1; then
    RUNTIME_FILES=("ManModbus" "qModMaster.ini")
elif [[ "$(declare -p RUNTIME_FILES)" != "declare -a"* ]]; then
    RUNTIME_FILES=("${RUNTIME_FILES}")
elif [[ ${#RUNTIME_FILES[@]} -eq 0 ]]; then
    RUNTIME_FILES=("ManModbus" "qModMaster.ini")
fi

# Icon candidates (first existing file wins)
if ! declare -p ICON_CANDIDATES >/dev/null 2>&1; then
    ICON_CANDIDATES=(
        "${SRC_DIR}/icons/connect-24.png"
        "${SRC_DIR}/icons/ethernet-port-16.png"
        "${SRC_DIR}/icons/plug-connect-16.png"
    )
fi

# Project version: parse from the project() line unless configured explicitly.
if [[ -z "${PROJECT_VERSION}" ]]; then
    PROJECT_VERSION="$(sed -n 's/.*project([^)]*VERSION[[:space:]]*\([0-9.]*\).*/\1/p' "${ROOT_DIR}/CMakeLists.txt" | head -n1)"
fi
if [[ -z "${PROJECT_VERSION}" ]]; then
    die "Unable to determine project version from ${ROOT_DIR}/CMakeLists.txt"
fi

APP_NAME="${PROJECT_NAME}"
if [[ -z "${DESKTOP_NAME}" ]]; then DESKTOP_NAME="${PROJECT_NAME}"; fi
if [[ -z "${DESKTOP_GENERIC_NAME}" ]]; then DESKTOP_GENERIC_NAME="${PROJECT_NAME}"; fi

#-----------------------------------------------------------------------------
# Helpers
#-----------------------------------------------------------------------------
TMP_ROOT="$(mktemp -d)"
cleanup() {
    rm -rf "$TMP_ROOT"
    if [[ -n "${APP_DIR:-}" ]]; then
        rm -rf "$APP_DIR"
    fi
}
trap cleanup EXIT

require_tool() {
    command -v "$1" >/dev/null 2>&1 || die "Required tool not found: $1 ($2)"
}

find_qmake() {
    local requested="${1:-}"
    local candidates=()
    local c tool ver major

    if [[ -n "${QT_DIR}" ]]; then
        if [[ "${requested}" == "6" ]]; then
            candidates+=("${QT_DIR}/bin/qmake6" "${QT_DIR}/bin/qmake")
        elif [[ "${requested}" == "5" ]]; then
            candidates+=("${QT_DIR}/bin/qmake5" "${QT_DIR}/bin/qmake-qt5" "${QT_DIR}/bin/qmake")
        else
            candidates+=("${QT_DIR}/bin/qmake6" "${QT_DIR}/bin/qmake5" "${QT_DIR}/bin/qmake-qt5" "${QT_DIR}/bin/qmake")
        fi
    fi

    case "${requested}" in
        6) candidates+=(qmake6 qmake) ;;
        5) candidates+=(qmake5 qmake-qt5 qmake) ;;
        *) candidates+=(qmake6 qmake qmake-qt5) ;;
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
        if [[ -z "${requested}" || "${major}" == "${requested}" ]]; then
            printf '%s\n' "$tool"
            return 0
        fi
    done
    return 1
}

check_elf_arch() {
    local label="$1"
    local path="$2"
    local machine=""

    if ! command -v readelf >/dev/null 2>&1; then
        return 0
    fi

    machine="$(LC_ALL=C readelf -h "${path}" 2>/dev/null | sed -n 's/^[[:space:]]*Machine:[[:space:]]*//p' | head -n1)"
    [[ -n "${machine}" ]] || return 0

    case "${DEPLOY_ARCH}" in
        x86_64)
            [[ "${machine}" == *"X86-64"* ]] || die "${label} architecture mismatch: expected x86_64, got ${machine}"
            ;;
        aarch64)
            [[ "${machine}" == *"AArch64"* ]] || die "${label} architecture mismatch: expected aarch64, got ${machine}"
            ;;
    esac
}

#-----------------------------------------------------------------------------
# Parse arguments (highest precedence)
#-----------------------------------------------------------------------------
CLI_FORMAT=""
CLI_HAVE_FORMAT=0
CLI_QT_DIR=""
CLI_HAVE_QT_DIR=0
CLI_QT_VERSION=""
CLI_HAVE_QT_VERSION=0
CLI_FORCE=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --format=*)
            CLI_FORMAT="${1#*=}"
            CLI_HAVE_FORMAT=1
            shift
            ;;
        --format)
            CLI_FORMAT="${2:-}"
            CLI_HAVE_FORMAT=1
            shift 2
            ;;
        --appimage)
            CLI_FORMAT="appimage"
            CLI_HAVE_FORMAT=1
            shift
            ;;
        --zip)
            CLI_FORMAT="zip"
            CLI_HAVE_FORMAT=1
            shift
            ;;
        --all)
            CLI_FORMAT="all"
            CLI_HAVE_FORMAT=1
            shift
            ;;
        --qt-dir=*)
            CLI_QT_DIR="${1#*=}"
            CLI_HAVE_QT_DIR=1
            shift
            ;;
        --qt-dir)
            CLI_QT_DIR="${2:-}"
            CLI_HAVE_QT_DIR=1
            shift 2
            ;;
        --qt-version=*)
            CLI_QT_VERSION="${1#*=}"
            CLI_HAVE_QT_VERSION=1
            shift
            ;;
        --qt-version)
            CLI_QT_VERSION="${2:-}"
            CLI_HAVE_QT_VERSION=1
            shift 2
            ;;
        --force)
            CLI_FORCE=1
            shift
            ;;
        --help|-h)
            cat <<EOF
Usage: $0 [--format=appimage|zip|all|--appimage|--zip|--all] [--qt-dir=PATH] [--qt-version=5|6] [--force]

Formats:
  appimage  build the linuxdeploy AppImage (also --appimage)
  zip       build the AppImage, then create a ZIP containing that AppImage (also --zip)
  all       build both artifacts (also --all; default)

Options:
  --qt-dir=PATH     Explicit Qt installation directory (also passed to CMake)
  --qt-version=5|6  Force the Qt major version used by CMake (and the deploy tools)
  --force           Overwrite existing final artifacts
  --help            Show this help
EOF
            exit 0
            ;;
        *) die "Unknown argument: $1" ;;
    esac
done

if (( CLI_HAVE_FORMAT )); then FORMAT="${CLI_FORMAT}"; fi
if (( CLI_HAVE_QT_DIR )); then QT_DIR="${CLI_QT_DIR}"; fi
if (( CLI_HAVE_QT_VERSION )); then QT_VERSION="${CLI_QT_VERSION}"; fi
if (( CLI_FORCE )); then FORCE=1; fi

if [[ -n "${QT_VERSION}" && "${QT_VERSION}" != "5" && "${QT_VERSION}" != "6" ]]; then
    die "Invalid --qt-version: ${QT_VERSION} (use 5 or 6)"
fi

QT_VERSION_SET=0
if [[ -n "${QT_VERSION}" ]]; then
    QT_VERSION_SET=1
fi

#-----------------------------------------------------------------------------
# Validate requested format and detect architecture
#-----------------------------------------------------------------------------
case "${FORMAT}" in
    appimage|zip|all) ;;
    *) die "Invalid format: ${FORMAT} (use appimage, zip, or all)" ;;
esac

HOST_ARCH="$(uname -m)"
case "$HOST_ARCH" in
    x86_64) DEPLOY_ARCH="x86_64" ;;
    aarch64|arm64) DEPLOY_ARCH="aarch64" ;;
    *) die "Unsupported architecture: $HOST_ARCH" ;;
esac

APP_DIR="${DIST_DIR}/${APP_NAME}-${DEPLOY_ARCH}.AppDir"
APPIMAGE_OUT="${DIST_DIR}/${PROJECT_NAME}-v${PROJECT_VERSION}-${DEPLOY_ARCH}.AppImage"
ZIP_OUT="${DIST_DIR}/${PROJECT_NAME}-v${PROJECT_VERSION}-${DEPLOY_ARCH}.zip"
DESKTOP_FILE="${DIST_DIR}/${APP_NAME}.desktop"
ICON_FILE="${DIST_DIR}/${APP_NAME}.png"

log "Host architecture: ${HOST_ARCH} (deploy arch: ${DEPLOY_ARCH})"
log "Project: ${PROJECT_NAME} v${PROJECT_VERSION}"
log "Format(s): ${FORMAT}"

# Check final artifacts before doing the expensive build. ZIP-only requests do
# not require a pre-existing AppImage: the AppImage is built as an intermediate.
if (( FORCE == 0 )); then
    if [[ "$FORMAT" == "appimage" || "$FORMAT" == "all" ]] && [[ -f "$APPIMAGE_OUT" ]]; then
        die "AppImage artifact already exists: $APPIMAGE_OUT (use --force to overwrite)"
    fi
    if [[ "$FORMAT" == "zip" || "$FORMAT" == "all" ]] && [[ -f "$ZIP_OUT" ]]; then
        die "ZIP artifact already exists: $ZIP_OUT (use --force to overwrite)"
    fi
fi

#-----------------------------------------------------------------------------
# Prerequisites
#-----------------------------------------------------------------------------
require_tool cmake "CMake >= 3.16 (the project minimum)"
if [[ "$FORMAT" == "zip" || "$FORMAT" == "all" ]]; then
    require_tool zip "zip (for Linux ZIP packages)"
fi

#-----------------------------------------------------------------------------
# Locate Qt installation and pick matching qmake
#-----------------------------------------------------------------------------
if [[ -n "${QT_DIR}" && ! -d "${QT_DIR}" ]]; then
    die "--qt-dir does not exist: ${QT_DIR}"
fi
if [[ -n "${QT_DIR}" ]]; then
    export PATH="${QT_DIR}/bin:${PATH}"
fi

QMAKE_BIN="$(find_qmake "${QT_VERSION}" || true)"
[[ -n "${QMAKE_BIN}" ]] || die "qmake not found for Qt ${QT_VERSION:-AUTO}; install matching Qt or pass --qt-dir"

QT_VERSION_FULL="$("${QMAKE_BIN}" -query QT_VERSION 2>/dev/null || true)"
if [[ -n "${QT_DIR}" ]]; then
    QT_INSTALL_DIR="${QT_DIR}"
else
    QT_INSTALL_DIR="$("${QMAKE_BIN}" -query QT_INSTALL_PREFIX 2>/dev/null || true)"
fi
if [[ "${QT_INSTALL_DIR}" == "Unknown" ]]; then QT_INSTALL_DIR=""; fi

if (( QT_VERSION_SET )); then
    log "Using Qt ${QT_VERSION} toolchain (${QMAKE_BIN})"
else
    log "Using Qt AUTO toolchain (prefers Qt 6, falls back to Qt 5; ${QMAKE_BIN})"
fi
[[ -n "${QT_INSTALL_DIR}" ]] && log "Qt install dir: ${QT_INSTALL_DIR}"
[[ -n "${QT_VERSION_FULL}" ]] && log "Qt version: ${QT_VERSION_FULL}"

#-----------------------------------------------------------------------------
# Locate linuxdeploy AppImages (deploy/ preferred, fall back to dist/)
#-----------------------------------------------------------------------------
LINUXDEPLOY=""
LINUXDEPLOY_QT=""

for cand_dir in "${DEPLOY_DIR}" "${DIST_DIR}"; do
    if [[ -f "${cand_dir}/linuxdeploy-${DEPLOY_ARCH}.AppImage" && \
          -f "${cand_dir}/linuxdeploy-plugin-qt-${DEPLOY_ARCH}.AppImage" ]]; then
        LINUXDEPLOY="${cand_dir}/linuxdeploy-${DEPLOY_ARCH}.AppImage"
        LINUXDEPLOY_QT="${cand_dir}/linuxdeploy-plugin-qt-${DEPLOY_ARCH}.AppImage"
        break
    fi
done

# Every format builds an AppImage, including ZIP-only requests (the ZIP wraps
# the AppImage), so both linuxdeploy components are required here.
[[ -n "${LINUXDEPLOY}" ]] || die "linuxdeploy-${DEPLOY_ARCH}.AppImage not found in deploy/ or dist/"
[[ -n "${LINUXDEPLOY_QT}" ]] || die "linuxdeploy-plugin-qt-${DEPLOY_ARCH}.AppImage not found in deploy/ or dist/"
chmod +x "${LINUXDEPLOY}" "${LINUXDEPLOY_QT}" 2>/dev/null || true
check_elf_arch "linuxdeploy tool" "${LINUXDEPLOY}"
check_elf_arch "linuxdeploy Qt plugin" "${LINUXDEPLOY_QT}"

#-----------------------------------------------------------------------------
# Step 1: Build and install to dist/
#-----------------------------------------------------------------------------
log "Configuring and building in Release mode (install prefix: ${DIST_DIR})"
mkdir -p "${DIST_DIR}"

CMAKE_QT_ARGS=()
if [[ -n "${QT_DIR}" ]]; then
    CMAKE_QT_ARGS+=(-DCMAKE_PREFIX_PATH="${QT_DIR}")
elif [[ -n "${QT_INSTALL_DIR}" ]]; then
    CMAKE_QT_ARGS+=(-DCMAKE_PREFIX_PATH="${QT_INSTALL_DIR}")
fi
if (( QT_VERSION_SET )); then
    CMAKE_QT_ARGS+=(-DQT_MAJOR_VERSION="${QT_VERSION}")
fi

CMAKE_BUILD_ARGS=(
    -S "${SRC_DIR}"
    -B "${BUILD_DIR}"
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_INSTALL_PREFIX="${DIST_DIR}"
    -DBUILD_TESTING=OFF
)
if (( ${#CMAKE_QT_ARGS[@]} > 0 )); then
    CMAKE_BUILD_ARGS+=("${CMAKE_QT_ARGS[@]}")
fi

# Do not force a generator when reusing an existing build directory; otherwise
# a build tree created with a different generator would be reconfigured with
# Ninja and fail. Prefer Ninja only for a fresh build directory.
if [[ ! -f "${BUILD_DIR}/CMakeCache.txt" ]]; then
    if command -v ninja >/dev/null 2>&1; then
        CMAKE_BUILD_ARGS+=(-G Ninja)
    fi
fi

cmake "${CMAKE_BUILD_ARGS[@]}"
cmake --build "${BUILD_DIR}" --config Release
log "Build complete."

log "Installing to ${DIST_DIR}/"
cmake --install "${BUILD_DIR}" --prefix "${DIST_DIR}"

BINARY_PATH="${DIST_DIR}/bin/${APP_NAME}"
[[ -x "${BINARY_PATH}" ]] || die "Installed binary not found: ${BINARY_PATH}"
check_elf_arch "built binary" "${BINARY_PATH}"

# Confirm which Qt major version the build actually linked. This is the source
# of truth for selecting qmake and for passing -DQT_MAJOR_VERSION on subsequent
# runs. A forced --qt-version that differs from the build is an error.
SELECTED_QT_MAJOR=""
if command -v readelf >/dev/null 2>&1; then
    if readelf -d "${BINARY_PATH}" 2>/dev/null | grep -q 'libQt6Core\.so'; then
        SELECTED_QT_MAJOR="6"
    elif readelf -d "${BINARY_PATH}" 2>/dev/null | grep -q 'libQt5Core\.so'; then
        SELECTED_QT_MAJOR="5"
    fi
fi
if [[ -z "${SELECTED_QT_MAJOR}" ]] && command -v objdump >/dev/null 2>&1; then
    if objdump -p "${BINARY_PATH}" 2>/dev/null | grep -q 'libQt6Core\.so'; then
        SELECTED_QT_MAJOR="6"
    elif objdump -p "${BINARY_PATH}" 2>/dev/null | grep -q 'libQt5Core\.so'; then
        SELECTED_QT_MAJOR="5"
    fi
fi

if [[ -z "${SELECTED_QT_MAJOR}" ]]; then
    die "Unable to determine whether the built binary links Qt 5 or Qt 6"
fi
if [[ -n "${QT_VERSION}" && "${QT_VERSION}" != "${SELECTED_QT_MAJOR}" ]]; then
    die "Requested Qt ${QT_VERSION}, but the built binary links Qt ${SELECTED_QT_MAJOR}"
fi
QT_VERSION="${SELECTED_QT_MAJOR}"

# Resolve qmake and Qt library/plugin paths for the Qt that was actually built.
QMAKE_BIN="$(find_qmake "${QT_VERSION}" || true)"
[[ -n "${QMAKE_BIN}" ]] || die "Unable to find qmake for Qt ${QT_VERSION}"
export QMAKE="${QMAKE_BIN}"

QT_INSTALL_DIR="$("${QMAKE_BIN}" -query QT_INSTALL_PREFIX 2>/dev/null || true)"
if [[ -z "${QT_INSTALL_DIR}" || "${QT_INSTALL_DIR}" == "Unknown" ]]; then
    QT_INSTALL_DIR="${QT_DIR:-}"
fi

QT_LIBS="$("${QMAKE_BIN}" -query QT_INSTALL_LIBS 2>/dev/null || true)"
if [[ -z "${QT_LIBS}" || "${QT_LIBS}" == "Unknown" ]]; then
    QT_LIBS="${QT_INSTALL_DIR}/lib"
fi
if [[ -n "${QT_LIBS}" && -d "${QT_LIBS}" ]]; then
    export LD_LIBRARY_PATH="${QT_LIBS}${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
fi

QT_PLUGIN_DIR="$("${QMAKE_BIN}" -query QT_INSTALL_PLUGINS 2>/dev/null || true)"
if [[ -z "${QT_PLUGIN_DIR}" || "${QT_PLUGIN_DIR}" == "Unknown" ]]; then
    if [[ -n "${QT_INSTALL_DIR}" && -d "${QT_INSTALL_DIR}/plugins" ]]; then
        QT_PLUGIN_DIR="${QT_INSTALL_DIR}/plugins"
    else
        QT_PLUGIN_DIR=""
    fi
fi

log "Using Qt ${QT_VERSION} (qmake: ${QMAKE_BIN})"

# Ask linuxdeploy-plugin-qt to bundle the headless platforms in addition to the
# default platform plugin. Use a scalar variable: bash cannot export arrays as
# environment variables.
EXTRA_PLATFORM_PLUGINS_LIST=""
if [[ -n "${QT_PLUGIN_DIR}" && -d "${QT_PLUGIN_DIR}/platforms" ]]; then
    for plugin in libqoffscreen.so libqminimal.so; do
        if [[ -f "${QT_PLUGIN_DIR}/platforms/${plugin}" ]]; then
            if [[ -n "${EXTRA_PLATFORM_PLUGINS_LIST}" ]]; then
                EXTRA_PLATFORM_PLUGINS_LIST+=";"
            fi
            EXTRA_PLATFORM_PLUGINS_LIST+="${plugin}"
        fi
    done
fi
if [[ -n "${EXTRA_PLATFORM_PLUGINS_LIST}" ]]; then
    export EXTRA_PLATFORM_PLUGINS="${EXTRA_PLATFORM_PLUGINS_LIST}"
    log "Bundling extra Qt platform plugin(s): ${EXTRA_PLATFORM_PLUGINS}"
fi

#-----------------------------------------------------------------------------
# Step 2: Copy runtime project files into dist/bin/
#-----------------------------------------------------------------------------
log "Copying runtime project files into ${DIST_DIR}/bin/"
for f in "${RUNTIME_FILES[@]}"; do
    src="${SRC_DIR}/${f}"
    if [[ -e "$src" ]]; then
        dest="${DIST_DIR}/bin/$(basename "$f")"
        rm -rf "$dest"
        cp -r "$src" "${DIST_DIR}/bin/"
        log "  copied $f"
    else
        log "  (skip, not found) $f"
    fi
done

#-----------------------------------------------------------------------------
# Step 3: Build the AppImage via linuxdeploy
#-----------------------------------------------------------------------------
log "Building AppImage with linuxdeploy (arch: ${DEPLOY_ARCH})"

rm -rf "$APP_DIR"
mkdir -p \
    "$APP_DIR/usr/bin" \
    "$APP_DIR/usr/lib" \
    "$APP_DIR/usr/share/applications" \
    "$APP_DIR/usr/share/icons/hicolor/24x24/apps"

# Copy installed app into AppDir
cp -r "${DIST_DIR}/bin/." "${APP_DIR}/usr/bin/"

# Desktop file
cat > "${DESKTOP_FILE}" <<EOF
[Desktop Entry]
Type=Application
Name=${DESKTOP_NAME}
GenericName=${DESKTOP_GENERIC_NAME}
Comment=${DESKTOP_COMMENT}
Exec=${APP_NAME}
Icon=${APP_NAME}
Terminal=false
Categories=${DESKTOP_CATEGORIES}
EOF

cp "$DESKTOP_FILE" "${APP_DIR}/usr/share/applications/${APP_NAME}.desktop"

# Icon
ICON_SRC=""
for cand in "${ICON_CANDIDATES[@]}"; do
    if [[ -f "$cand" ]]; then
        ICON_SRC="$cand"
        break
    fi
done

if [[ -n "$ICON_SRC" ]]; then
    cp "$ICON_SRC" "${ICON_FILE}"
    cp "${ICON_FILE}" "${APP_DIR}/usr/share/icons/hicolor/24x24/apps/${APP_NAME}.png"
    log "  icon: $ICON_SRC -> hicolor/24x24/apps/${APP_NAME}.png"
else
    log "  (no icon found, proceeding without icon)"
    ICON_FILE=""
fi

# Run linuxdeploy from the original AppImage. APPIMAGE_EXTRACT_AND_RUN makes the
# runtime self-extract when FUSE is unavailable. Keeping the original Qt plugin
# next to linuxdeploy preserves linuxdeploy's plugin discovery and avoids
# copying a bare plugin ELF out of its AppImage.
LINUXDEPLOY_ARGS=(
    --appdir "$APP_DIR"
    --output appimage
    --plugin qt
    --desktop-file "${APP_DIR}/usr/share/applications/${APP_NAME}.desktop"
)

if [[ -n "$ICON_FILE" && -f "${APP_DIR}/usr/share/icons/hicolor/24x24/apps/${APP_NAME}.png" ]]; then
    LINUXDEPLOY_ARGS+=(--icon-file "${APP_DIR}/usr/share/icons/hicolor/24x24/apps/${APP_NAME}.png")
fi

LOCAL_WD="${TMP_ROOT}/appimage-build"
mkdir -p "$LOCAL_WD"

log "Running linuxdeploy with plugin qt..."
if ! ( cd "$LOCAL_WD" && APPIMAGE_EXTRACT_AND_RUN=1 "$LINUXDEPLOY" "${LINUXDEPLOY_ARGS[@]}" ); then
    die "linuxdeploy failed. If FUSE is unavailable, ensure the AppImage runtime supports APPIMAGE_EXTRACT_AND_RUN."
fi

# Move output to final artifact path
log "Finalizing AppImage artifact"
found=""
for candidate in "${LOCAL_WD}"/*.AppImage "${APP_DIR}"/*.AppImage; do
    if [[ -f "$candidate" ]]; then
        found="$candidate"
        break
    fi
done

[[ -n "$found" ]] || die "AppImage was not produced (looked in ${LOCAL_WD} and ${APP_DIR})"
mv "$found" "$APPIMAGE_OUT"

chmod +x "$APPIMAGE_OUT"
check_elf_arch "generated AppImage" "$APPIMAGE_OUT"
log "AppImage created: $APPIMAGE_OUT"
log "Size: $(du -h "$APPIMAGE_OUT" | cut -f1)"

# Cleanup AppDir
rm -rf "$APP_DIR"

#-----------------------------------------------------------------------------
# Step 4: ZIP package containing only this architecture's AppImage
#-----------------------------------------------------------------------------
if [[ "$FORMAT" == "zip" || "$FORMAT" == "all" ]]; then
    log "Creating ZIP package (arch: ${DEPLOY_ARCH}) containing only the AppImage"

    rm -f "$ZIP_OUT"
    zip -j "$ZIP_OUT" "$APPIMAGE_OUT"

    [[ -f "$ZIP_OUT" ]] || die "ZIP was not produced: $ZIP_OUT"
    if command -v unzip >/dev/null 2>&1; then
        zip_entries="$(unzip -Z1 "$ZIP_OUT" 2>/dev/null || true)"
        if [[ "${zip_entries}" != "$(basename "$APPIMAGE_OUT")" ]]; then
            die "ZIP archive must contain only $(basename "$APPIMAGE_OUT"); found: ${zip_entries:-<none>}"
        fi
    fi
    log "ZIP created: $ZIP_OUT"
    log "ZIP contents: $(basename "$APPIMAGE_OUT") (the only entry)"
    log "To use: extract the ZIP, then run the extracted AppImage (chmod +x if needed)."
    log "Size: $(du -h "$ZIP_OUT" | cut -f1)"
fi

#-----------------------------------------------------------------------------
# Done
#-----------------------------------------------------------------------------
log "Done. Artifacts in ${DIST_DIR}/"
