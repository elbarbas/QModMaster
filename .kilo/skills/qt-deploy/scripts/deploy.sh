#!/usr/bin/env bash
#
# deploy.sh — Cross-platform deployment dispatcher for Qt 5/6 C++/QML apps.
#
# Detects the host OS and delegates to the appropriate platform-specific
# deployment script. No cross-compilation — run on the target OS.
#
# Supported hosts:
#   Linux   -> scripts/deploy_linux.sh  (AppImage + ZIP containing the AppImage)
#   Windows (MSYS2/MinGW/Git Bash) -> scripts/deploy_windows.ps1 via pwsh/powershell
#
# Usage:
#   ./deploy.sh [--format=appimage|zip|all] [--qt-dir=PATH] [--qt-version=5|6] [--force]
#
# On Windows, Linux-style --qt-dir/--qt-version/--force options are translated
# to the corresponding PowerShell parameters (-QtDir/-QtMajorVersion/-Force).
#
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

#-----------------------------------------------------------------------------
# Detect host OS
#-----------------------------------------------------------------------------
HOST_OS="$(uname -s)"

case "$HOST_OS" in
    Linux)
        PLATFORM_SCRIPT="${SCRIPT_DIR}/deploy_linux.sh"
        ;;
    MINGW*|MSYS*|CYGWIN*|Windows_NT)
        if command -v pwsh >/dev/null 2>&1; then
            PS_EXE="pwsh"
        elif command -v powershell >/dev/null 2>&1; then
            PS_EXE="powershell"
        else
            echo "[deploy] ERROR: PowerShell (pwsh or powershell) is required on Windows." >&2
            exit 1
        fi

        PS_ARGS=()
        while [[ $# -gt 0 ]]; do
            case "$1" in
                --qt-dir=*)
                    PS_ARGS+=("-QtDir" "${1#*=}")
                    shift
                    ;;
                --qt-dir)
                    PS_ARGS+=("-QtDir" "${2:-}")
                    shift 2
                    ;;
                --qt-version=*)
                    PS_ARGS+=("-QtMajorVersion" "${1#*=}")
                    shift
                    ;;
                --qt-version)
                    PS_ARGS+=("-QtMajorVersion" "${2:-}")
                    shift 2
                    ;;
                --force)
                    PS_ARGS+=("-Force")
                    shift
                    ;;
                --format=*|--format|--appimage|--zip|--all)
                    # Windows deployment always produces the win64 ZIP. Accept the
                    # Linux-style format flags for cross-platform callers.
                    if [[ "$1" == "--format" ]]; then
                        shift 2
                    else
                        shift
                    fi
                    ;;
                *)
                    PS_ARGS+=("$1")
                    shift
                    ;;
            esac
        done

        if [[ ! -f "${SCRIPT_DIR}/deploy_windows.ps1" ]]; then
            echo "[deploy] ERROR: Platform script not found: ${SCRIPT_DIR}/deploy_windows.ps1" >&2
            exit 1
        fi
        if (( ${#PS_ARGS[@]} > 0 )); then
            exec "$PS_EXE" -NoProfile -File "${SCRIPT_DIR}/deploy_windows.ps1" "${PS_ARGS[@]}"
        else
            exec "$PS_EXE" -NoProfile -File "${SCRIPT_DIR}/deploy_windows.ps1"
        fi
        ;;
    Darwin)
        echo "[deploy] ERROR: macOS deployment is not yet implemented in this skill." >&2
        echo "[deploy]       Use macdeployqt manually on the target macOS machine." >&2
        exit 1
        ;;
    *)
        echo "[deploy] ERROR: Unsupported host OS: ${HOST_OS}" >&2
        echo "[deploy]       Supported: Linux, Windows (MSYS2/MinGW/Git Bash)" >&2
        exit 1
        ;;
esac

#-----------------------------------------------------------------------------
# Verify the platform script exists, make executable, and forward arguments
#-----------------------------------------------------------------------------
if [[ ! -f "$PLATFORM_SCRIPT" ]]; then
    echo "[deploy] ERROR: Platform script not found: $PLATFORM_SCRIPT" >&2
    exit 1
fi

chmod +x "$PLATFORM_SCRIPT" 2>/dev/null || true
exec "$PLATFORM_SCRIPT" "$@"
