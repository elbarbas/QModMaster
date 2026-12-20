#!/usr/bin/env bash
#
# deploy_linux.sh — Linux deployment for Qt 6 C++/QML applications (CMake).
#
# Produces standalone artifacts for the host architecture (x86_64 or aarch64).
# Run on the target machine; no cross-compilation.
#
# Supported formats:
#   appimage  — linuxdeploy AppImage (self-contained, no system Qt needed)
#   zip       — generic zip of dist/bin/ + runtime files
#
# Usage:
#   ./deploy_linux.sh --format appimage        # default
#   ./deploy_linux.sh --format zip
#   ./deploy_linux.sh --format all
#   ./deploy_linux.sh --qt-dir /path/to/Qt     # explicit Qt installation
#   ./deploy_linux.sh --qt-version 6           # force Qt 6 toolchain
#
# Configuration can be overridden via environment variables or a
# deploy.conf file sourced from the project root.
#
set -euo pipefail

#-----------------------------------------------------------------------------
# Source project-specific deploy config if present
#-----------------------------------------------------------------------------
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/../../../.." && pwd)"

CONFIG_FILE="${ROOT_DIR}/deploy.conf"
if [[ -f "${CONFIG_FILE}" ]]; then
    # shellcheck source=/dev/null
    source "${CONFIG_FILE}"
fi

#-----------------------------------------------------------------------------
# Configuration (overridable via environment)
#-----------------------------------------------------------------------------
PROJECT_NAME="${PROJECT_NAME:-qModMaster}"
PROJECT_VERSION="${PROJECT_VERSION:-1.0.0}"
BUILD_DIR="${BUILD_DIR:-${ROOT_DIR}/build}"
DIST_DIR="${DIST_DIR:-${ROOT_DIR}/dist}"
DEPLOY_DIR="${DEPLOY_DIR:-${ROOT_DIR}/deploy}"
SRC_DIR="${SRC_DIR:-${ROOT_DIR}}"

APP_NAME="${PROJECT_NAME}"

DESKTOP_FILE="${DIST_DIR}/${APP_NAME}.desktop"
ICON_FILE="${DIST_DIR}/${APP_NAME}.png"

# Runtime files copied alongside the binary. Default excludes the Windows-only
# .manifest; projects can extend via deploy.conf.
DEFAULT_RUNTIME_FILES=("ManModbus" "qModMaster.ini")
RUNTIME_FILES=("${RUNTIME_FILES[@]:-${DEFAULT_RUNTIME_FILES[@]}}")

# Desktop file fields
DESKTOP_NAME="${DESKTOP_NAME:-${PROJECT_NAME}}"
DESKTOP_GENERIC_NAME="${DESKTOP_GENERIC_NAME:-${PROJECT_NAME}}"
DESKTOP_COMMENT="${DESKTOP_COMMENT:-Qt 6 application}"
DESKTOP_CATEGORIES="${DESKTOP_CATEGORIES:-Utility;}"

# Icon candidates (first existing file wins)
ICON_CANDIDATES=(
    "${SRC_DIR}/icons/connect-24.png"
    "${SRC_DIR}/icons/ethernet-port-16.png"
    "${SRC_DIR}/icons/plug-connect-16.png"
)

#-----------------------------------------------------------------------------
# Helpers
#-----------------------------------------------------------------------------
log() { printf '[deploy] %s\n' "$*"; }
die() { printf '[deploy] ERROR: %s\n' "$*" >&2; exit 1; }

require_tool() {
    command -v "$1" >/dev/null 2>&1 || die "Required tool not found: $1 ($2)"
}

#-----------------------------------------------------------------------------
# Parse arguments
#-----------------------------------------------------------------------------
FORMAT="appimage"
QT_DIR=""
QT_VERSION=""
FORCE=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --format=*)
            FORMAT="${1#*=}"
            shift
            ;;
        --format)
            FORMAT="${2:-}"
            shift 2
            ;;
        --qt-dir=*)
            QT_DIR="${1#*=}"
            shift
            ;;
        --qt-dir)
            QT_DIR="${2:-}"
            shift 2
            ;;
        --qt-version=*)
            QT_VERSION="${1#*=}"
            shift
            ;;
        --qt-version)
            QT_VERSION="${2:-}"
            shift 2
            ;;
        --force)
            FORCE=1
            shift
            ;;
        --help|-h)
            cat <<EOF
Usage: $0 [--format=appimage|zip|all] [--qt-dir=PATH] [--qt-version=5|6] [--force]

Formats:
  appimage  linuxdeploy AppImage (default)
  zip       generic zip of dist/bin/ + runtime files
  all       both appimage and zip

Options:
  --qt-dir=PATH     Explicit Qt installation directory
  --qt-version=5|6  Force Qt major version toolchain (qtpaths vs qtpaths6)
  --force           Overwrite existing artifacts
  --help            Show this help
EOF
            exit 0
            ;;
        *) die "Unknown argument: $1" ;;
    esac
done

#-----------------------------------------------------------------------------
# Detect architecture
#-----------------------------------------------------------------------------
HOST_ARCH="$(uname -m)"
case "$HOST_ARCH" in
    x86_64) DEPLOY_ARCH="x86_64" ;;
    aarch64|arm64) DEPLOY_ARCH="aarch64" ;;
    *) die "Unsupported architecture: $HOST_ARCH" ;;
esac

APP_DIR="${DIST_DIR}/${APP_NAME}-${DEPLOY_ARCH}.AppDir"
APPIMAGE_OUT="${DIST_DIR}/${PROJECT_NAME}-v${PROJECT_VERSION}-${DEPLOY_ARCH}.AppImage"
ZIP_OUT="${DIST_DIR}/${PROJECT_NAME}-v${PROJECT_VERSION}-${DEPLOY_ARCH}.zip"

log "Host architecture: ${HOST_ARCH} (deploy arch: ${DEPLOY_ARCH})"
log "Project: ${PROJECT_NAME} v${PROJECT_VERSION}"
log "Format(s): ${FORMAT}"

#-----------------------------------------------------------------------------
# Validate requested format
#-----------------------------------------------------------------------------
case "$FORMAT" in
    appimage|zip|all) ;;
    *) die "Invalid format: ${FORMAT} (use appimage, zip, or all)" ;;
esac

#-----------------------------------------------------------------------------
# Prerequisites
#-----------------------------------------------------------------------------
require_tool cmake "CMake >= 3.22"
require_tool ninja "Ninja build system"

if [[ "$FORMAT" == "zip" || "$FORMAT" == "all" ]]; then
    require_tool zip "zip (for generic Linux packages)"
fi

#-----------------------------------------------------------------------------
# Locate Qt installation and pick qtpaths binary
#-----------------------------------------------------------------------------
if [[ -n "$QT_DIR" && -d "$QT_DIR" ]]; then
    QT_INSTALL_DIR="$QT_DIR"
else
    QT_INSTALL_DIR=""
fi

# Pick qtpaths based on requested/available Qt version
QTPATHS_BIN=""
if [[ -z "$QT_VERSION" ]]; then
    if command -v qtpaths6 >/dev/null 2>&1; then
        QTPATHS_BIN="qtpaths6"
        QT_VERSION="6"
    elif command -v qtpaths >/dev/null 2>&1; then
        QTPATHS_BIN="qtpaths"
        QT_VERSION="5"
    fi
elif [[ "$QT_VERSION" == "6" ]]; then
    QTPATHS_BIN="qtpaths6"
elif [[ "$QT_VERSION" == "5" ]]; then
    QTPATHS_BIN="qtpaths"
else
    die "Invalid --qt-version: ${QT_VERSION} (use 5 or 6)"
fi

if [[ -n "$QTPATHS_BIN" && -z "$QT_INSTALL_DIR" ]]; then
    QT_INSTALL_DIR="$("$QTPATHS_BIN" --install 2>/dev/null || true)"
fi

[[ -n "$QTPATHS_BIN" ]] || die "qtpaths not found; install Qt or pass --qt-dir"

log "Using Qt ${QT_VERSION} toolchain (${QTPATHS_BIN})"
[[ -n "$QT_INSTALL_DIR" ]] && log "Qt install dir: ${QT_INSTALL_DIR}"

#-----------------------------------------------------------------------------
# Locate linuxdeploy AppImages (deploy/ preferred, fall back to dist/)
#-----------------------------------------------------------------------------
LINUXDEPLOY=""
LINUXDEPLOY_QT=""

for cand_dir in "${DEPLOY_DIR}" "${DIST_DIR}"; do
    if [[ -f "${cand_dir}/linuxdeploy-${DEPLOY_ARCH}.AppImage" ]]; then
        LINUXDEPLOY="${cand_dir}/linuxdeploy-${DEPLOY_ARCH}.AppImage"
    fi
    if [[ -f "${cand_dir}/linuxdeploy-plugin-qt-${DEPLOY_ARCH}.AppImage" ]]; then
        LINUXDEPLOY_QT="${cand_dir}/linuxdeploy-plugin-qt-${DEPLOY_ARCH}.AppImage"
    fi
    if [[ -n "$LINUXDEPLOY" && -n "$LINUXDEPLOY_QT" ]]; then
        break
    fi
done

# Validate arch match between host and tool
if [[ -n "$LINUXDEPLOY" ]]; then
    TOOL_ARCH_FILE="$(basename "$LINUXDEPLOY")"
    if [[ "$TOOL_ARCH_FILE" != *"-${DEPLOY_ARCH}.AppImage" ]]; then
        die "Architecture mismatch: host is ${DEPLOY_ARCH} but linuxdeploy tool is ${TOOL_ARCH_FILE}"
    fi
fi

if [[ "$FORMAT" == "appimage" || "$FORMAT" == "all" ]]; then
    [[ -n "$LINUXDEPLOY" ]] || die "linuxdeploy-${DEPLOY_ARCH}.AppImage not found in deploy/ or dist/"
    [[ -n "$LINUXDEPLOY_QT" ]] || die "linuxdeploy-plugin-qt-${DEPLOY_ARCH}.AppImage not found in deploy/ or dist/"
    chmod +x "$LINUXDEPLOY" "$LINUXDEPLOY_QT" 2>/dev/null || true
fi

#-----------------------------------------------------------------------------
# Step 1: Build and install to dist/
#-----------------------------------------------------------------------------
log "Configuring and building in Release mode (install prefix: ${DIST_DIR})"
cmake -S "${SRC_DIR}" -B "${BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="${DIST_DIR}" \
    -G Ninja >/dev/null

cmake --build "${BUILD_DIR}" --config Release >/dev/null
log "Build complete."

log "Installing to ${DIST_DIR}/"
cmake --install "${BUILD_DIR}" --prefix "${DIST_DIR}" >/dev/null

BINARY_PATH="${DIST_DIR}/bin/${APP_NAME}"
[[ -x "$BINARY_PATH" ]] || die "Installed binary not found: ${BINARY_PATH}"

#-----------------------------------------------------------------------------
# Step 2: Copy runtime project files into dist/bin/
#-----------------------------------------------------------------------------
log "Copying runtime project files into ${DIST_DIR}/bin/"
for f in "${RUNTIME_FILES[@]}"; do
    src="${SRC_DIR}/${f}"
    if [[ -e "$src" ]]; then
        cp -r "$src" "${DIST_DIR}/bin/"
        log "  copied $f"
    else
        log "  (skip, not found) $f"
    fi
done

#-----------------------------------------------------------------------------
# Step 3: Build artifacts by format
#-----------------------------------------------------------------------------

if [[ "$FORMAT" == "appimage" || "$FORMAT" == "all" ]]; then
    #-----------------------------------------------------------------------------
    # Step 3a: AppImage via linuxdeploy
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

    if [[ -f "$DESKTOP_FILE" ]]; then
        cp "$DESKTOP_FILE" "${APP_DIR}/usr/share/applications/${APP_NAME}.desktop"
    fi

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

    # Place Qt plugin where linuxdeploy discovers it
    PLUGIN_DIR="${APP_DIR}/plugins/qt"
    mkdir -p "$PLUGIN_DIR"
    cp "$LINUXDEPLOY_QT" "$PLUGIN_DIR/"

    # Run linuxdeploy
    LINUXDEPLOY_ARGS=(
        --appdir "$APP_DIR"
        --output appimage
        --plugin qt
        --desktop-file "${APP_DIR}/usr/share/applications/${APP_NAME}.desktop"
    )

    if [[ -n "$ICON_FILE" && -f "${APP_DIR}/usr/share/icons/hicolor/24x24/apps/${APP_NAME}.png" ]]; then
        LINUXDEPLOY_ARGS+=(--icon-file "${APP_DIR}/usr/share/icons/hicolor/24x24/apps/${APP_NAME}.png")
    fi

    if [[ -n "$QT_INSTALL_DIR" && -d "$QT_INSTALL_DIR" ]]; then
        LINUXDEPLOY_ARGS+=(--qt-dir "$QT_INSTALL_DIR")
    fi

    log "Running linuxdeploy with plugin qt..."
    export APPDIR="$APP_DIR"
    "$LINUXDEPLOY" "${LINUXDEPLOY_ARGS[@]}"

    # Move output to final artifact path
    log "Finalizing AppImage artifact"
    shopt -s nullglob
    candidates=(
        "${DIST_DIR}"/${PROJECT_NAME}-*.AppImage
        "${DIST_DIR}"/${PROJECT_NAME}.AppImage
        "${ROOT_DIR}"/${PROJECT_NAME}-*.AppImage
        "${ROOT_DIR}"/${PROJECT_NAME}.AppImage
        "${APP_DIR}"/*.AppImage
    )
    shopt -u nullglob

    found=""
    for c in "${candidates[@]}"; do
        if [[ -f "$c" ]]; then
            found="$c"
            break
        fi
    done

    if [[ -n "$found" ]]; then
        mv "$found" "$APPIMAGE_OUT"
    fi

    [[ -f "$APPIMAGE_OUT" ]] || die "AppImage was not produced: $APPIMAGE_OUT"

    chmod +x "$APPIMAGE_OUT"
    log "AppImage created: $APPIMAGE_OUT"
    log "Size: $(du -h "$APPIMAGE_OUT" | cut -f1)"

    # Cleanup AppDir
    rm -rf "$APP_DIR"
fi

if [[ "$FORMAT" == "zip" || "$FORMAT" == "all" ]]; then
    #-----------------------------------------------------------------------------
    # Step 3b: Generic ZIP package
    #-----------------------------------------------------------------------------
    log "Building ZIP package (arch: ${DEPLOY_ARCH})"

    if [[ -f "$ZIP_OUT" && $FORCE -eq 0 ]]; then
        die "ZIP artifact already exists: $ZIP_OUT (use --force to overwrite)"
    fi

    # Stage files into a temp dir, then zip
    STAGE_DIR="$(mktemp -d)"
    trap 'rm -rf "$STAGE_DIR"' EXIT

    mkdir -p "${STAGE_DIR}/bin"
    cp -r "${DIST_DIR}/bin/." "${STAGE_DIR}/bin/"

    ZIP_CMD=(zip -r "$ZIP_OUT" bin)
    (cd "$STAGE_DIR" && "${ZIP_CMD[@]}" >/dev/null)

    [[ -f "$ZIP_OUT" ]] || die "ZIP was not produced: $ZIP_OUT"
    log "ZIP created: $ZIP_OUT"
    log "Size: $(du -h "$ZIP_OUT" | cut -f1)"
fi

#-----------------------------------------------------------------------------
# Done
#-----------------------------------------------------------------------------
log "Done. Artifacts in ${DIST_DIR}/"
