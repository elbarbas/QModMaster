#!/usr/bin/env bash
#
# deploy.sh — Cross-platform deployment dispatcher for Qt 6 C++/QML apps.
#
# Detects the host OS and delegates to the appropriate platform-specific
# deployment script. No cross-compilation — run on the target OS.
#
# Supported hosts:
#   Linux   -> scripts/deploy_linux.sh  (AppImage / ZIP)
#   Windows (MSYS2/MinGW/Git Bash) -> scripts/deploy_windows.ps1 via pwsh, or
#                                      scripts/deploy_windows.sh via bash
#
# Usage:
#   ./deploy.sh [--format=appimage|zip|all] [--qt-dir=PATH] [--qt-version=5|6]
#
# All arguments are forwarded to the platform-specific script.
#
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

#-----------------------------------------------------------------------------
# Detect host OS
#-----------------------------------------------------------------------------
HOST_OS="$(uname -s)"

case "$HOST_OS" in
    Linux)
        PLATFORM_SCRIPT="${SCRIPT_DIR}/deploy_linux.sh"
        ;;
    MINGW*|MSYS*|CYGWIN*|Windows_NT)
        # Windows via MSYS2/MinGW/Git Bash. Prefer PowerShell script if
        # pwsh is available; otherwise fall back to a bash port.
        if command -v pwsh >/dev/null 2>&1; then
            exec pwsh -NoProfile -File "${SCRIPT_DIR}/deploy_windows.ps1" "$@"
            exit $?
        fi
        PLATFORM_SCRIPT="${SCRIPT_DIR}/deploy_windows.sh"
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
# Verify the platform script exists
#-----------------------------------------------------------------------------
if [[ ! -f "$PLATFORM_SCRIPT" ]]; then
    echo "[deploy] ERROR: Platform script not found: $PLATFORM_SCRIPT" >&2
    exit 1
fi

#-----------------------------------------------------------------------------
# Make executable and forward all arguments
#-----------------------------------------------------------------------------
chmod +x "$PLATFORM_SCRIPT" 2>/dev/null || true
exec "$PLATFORM_SCRIPT" "$@"
