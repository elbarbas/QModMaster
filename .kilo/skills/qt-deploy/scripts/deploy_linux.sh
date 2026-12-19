#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(git -C "$SCRIPT_DIR" rev-parse --show-toplevel 2>/dev/null || cd "$SCRIPT_DIR/../../.." && pwd)"
DIST_DIR="$PROJECT_DIR/dist"
APP_NAME="qModMaster"

VERSION=$(grep -oP 'VERSION\s+\K[\d.]+' "$PROJECT_DIR/CMakeLists.txt" | head -1)
EXE="$DIST_DIR/bin/$APP_NAME"

# --- Pre-checks ---
if [[ ! -f "$EXE" ]]; then
    echo "ERROR: $EXE not found. Run 'cmake --install build' first." >&2
    exit 1
fi

echo "Validating shared library dependencies..."
MISSING=$(ldd "$EXE" 2>/dev/null | grep "not found" || true)
if [[ -n "$MISSING" ]]; then
    echo "WARNING: Missing libraries:"
    echo "$MISSING"
    exit 1
fi
echo "  All dependencies present."

# --- Create zip artifact ---
ZIP_NAME="${APP_NAME}-v${VERSION}-linux-x86_64.zip"
ZIP_PATH="$DIST_DIR/$ZIP_NAME"

if [[ -f "$ZIP_PATH" ]]; then
    rm -f "$ZIP_PATH"
fi

echo "Creating $ZIP_NAME..."
(cd "$DIST_DIR" && zip -r "$ZIP_PATH" bin/ lib/ plugins/ qml/ 2>/dev/null || \
 cd "$DIST_DIR" && zip -r "$ZIP_PATH" bin/ lib/ plugins/ 2>/dev/null || \
 cd "$DIST_DIR" && zip -r "$ZIP_PATH" bin/)

echo "✅ Zip: $ZIP_PATH"

# --- Optional: AppImage ---
if [[ "${1:-}" == "--appimage" ]]; then
    APPDIR="$DIST_DIR/${APP_NAME}-x86_64"
    rm -rf "$APPDIR"
    mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/lib" "$APPDIR/share/icons/hicolor/256x256/apps"

    cp "$EXE" "$APPDIR/usr/bin/$APP_NAME"
    cp -r "$DIST_DIR/lib/"* "$APPDIR/usr/lib/" 2>/dev/null || true
    cp -r "$DIST_DIR/plugins/"* "$APPDIR/usr/lib/" 2>/dev/null || true
    cp -r "$DIST_DIR/qml/"* "$APPDIR/usr/lib/" 2>/dev/null || true
    cp "$DIST_DIR/bin/qt.conf" "$APPDIR/usr/bin/" 2>/dev/null || true

    cat > "$APPDIR/${APP_NAME}.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=$APP_NAME
Exec=$APP_NAME
Icon=$APP_NAME
Categories=Utility;
EOF

    ICON_SRC="$PROJECT_DIR/resources/${APP_NAME}.png"
    [[ -f "$ICON_SRC" ]] && cp "$ICON_SRC" "$APPDIR/share/icons/hicolor/256x256/apps/${APP_NAME}.png"

    LINUXDEPLOY="$PROJECT_DIR/deploy/linuxdeploy-x86_64.AppImage"
    QT_PLUGIN="$PROJECT_DIR/deploy/linuxdeploy-plugin-qt-x86_64.AppImage"

    if [[ ! -f "$LINUXDEPLOY" || ! -f "$QT_PLUGIN" ]]; then
        echo "WARNING: linuxdeploy tools not found. Skipping AppImage." >&2
        exit 0
    fi
    chmod +x "$LINUXDEPLOY" "$QT_PLUGIN"

    echo "Building AppImage..."
    "$LINUXDEPLOY" \
        --appdir "$APPDIR" \
        --plugin "$QT_PLUGIN" \
        --desktop-file "$APPDIR/${APP_NAME}.desktop" \
        --output appimage

    FINAL="$DIST_DIR/${APP_NAME}-v${VERSION}-x86_64.AppImage"
    mv "$DIST_DIR/${APP_NAME}-x86_64.AppImage" "$FINAL" 2>/dev/null || true
    echo "✅ AppImage: $FINAL"
fi
