#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/../../../.." && pwd)"
DIST_DIR="$PROJECT_DIR/dist"
APP_NAME="qModMaster"

# --- Detect architecture ---
ARCH=$(uname -m)
case "$ARCH" in
    x86_64)   ARCH_NAME="x86_64" ;;
    aarch64)  ARCH_NAME="aarch64" ;;
    arm64)    ARCH_NAME="aarch64" ;;
    *)        echo "ERROR: Unsupported architecture: $ARCH" >&2; exit 1 ;;
esac

echo "Target architecture: $ARCH_NAME"

# --- Pre-checks ---
if [[ ! -f "$DIST_DIR/bin/$APP_NAME" ]]; then
    echo "ERROR: $DIST_DIR/bin/$APP_NAME not found. Run 'cmake --install build' first." >&2
    exit 1
fi

# --- Extract version from project() line in CMakeLists.txt ---
VERSION=$(grep -oE 'project\([^)]*VERSION\s+[0-9.]+' "$PROJECT_DIR/CMakeLists.txt" \
    | grep -oE '[0-9.]+' | head -1)
if [[ -z "$VERSION" ]]; then
    echo "ERROR: Could not extract version from CMakeLists.txt project() line." >&2
    exit 1
fi

echo "Validating shared library dependencies..."
MISSING=$(ldd "$DIST_DIR/bin/$APP_NAME" 2>/dev/null | grep "not found" || true)
if [[ -n "$MISSING" ]]; then
    echo "WARNING: Missing libraries:"
    echo "$MISSING"
    exit 1
fi
echo "  All dependencies present."

# --- Copy project files needed at runtime ---
echo "Copying runtime project files..."
if [[ -d "$PROJECT_DIR/ManModbus" ]]; then
    rm -rf "$DIST_DIR/bin/ManModbus"
    cp -r "$PROJECT_DIR/ManModbus" "$DIST_DIR/bin/ManModbus"
    echo "  Copied ManModbus/"
fi
if [[ -f "$PROJECT_DIR/qModMaster.ini" ]]; then
    cp "$PROJECT_DIR/qModMaster.ini" "$DIST_DIR/bin/"
    echo "  Copied qModMaster.ini"
fi
if [[ -f "$PROJECT_DIR/qModmaster.exe.manifest" ]]; then
    cp "$PROJECT_DIR/qModmaster.exe.manifest" "$DIST_DIR/bin/"
    echo "  Copied qModmaster.exe.manifest"
fi

# --- AppImage: standalone format for Linux ---
# AppImage bundles Qt libraries, plugins, QML, and project files into a single
# distributable file that runs on most Linux distributions without installation
# or system Qt dependencies.
if [[ "${1:-}" == "--appimage" ]]; then
    APPDIR="$DIST_DIR/${APP_NAME}-${ARCH_NAME}.AppDir"
    rm -rf "$APPDIR"
    mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/lib" "$APPDIR/share/icons/hicolor/256x256/apps"

    cp "$DIST_DIR/bin/$APP_NAME" "$APPDIR/usr/bin/$APP_NAME"
    cp -r "$DIST_DIR/lib/"* "$APPDIR/usr/lib/" 2>/dev/null || true
    cp -r "$DIST_DIR/plugins/"* "$APPDIR/usr/lib/" 2>/dev/null || true
    cp -r "$DIST_DIR/qml/"* "$APPDIR/usr/lib/" 2>/dev/null || true
    cp "$DIST_DIR/bin/qt.conf" "$APPDIR/usr/bin/" 2>/dev/null || true

    # Bundle project files into AppDir
    if [[ -d "$DIST_DIR/bin/ManModbus" ]]; then
        cp -r "$DIST_DIR/bin/ManModbus" "$APPDIR/usr/bin/ManModbus"
    fi
    if [[ -f "$DIST_DIR/bin/qModMaster.ini" ]]; then
        cp "$DIST_DIR/bin/qModMaster.ini" "$APPDIR/usr/bin/"
    fi

    ICON_SRC="$PROJECT_DIR/resources/${APP_NAME}.png"
    HAS_ICON=0
    if [[ -f "$ICON_SRC" ]]; then
        cp "$ICON_SRC" "$APPDIR/share/icons/hicolor/256x256/apps/${APP_NAME}.png"
        HAS_ICON=1
    else
        # Create a minimal valid 256x256 blue PNG icon as default
        python3 -c "
import struct, zlib, binascii
w, h = 256, 256
png = b'\x89PNG\r\n\x1a\n'
ihdr = struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)
png += struct.pack('>I', 13) + b'IHDR' + ihdr + struct.pack('>I', binascii.crc32(b'IHDR'+ihdr) & 0xFFFFFFFF)
raw = bytearray()
for _ in range(h):
    raw.append(0)
    raw.extend(b'\x00\x00\xff' * w)
comp = zlib.compress(bytes(raw))
png += struct.pack('>I', len(comp)) + b'IDAT' + comp + struct.pack('>I', binascii.crc32(b'IDAT'+comp) & 0xFFFFFFFF)
png += struct.pack('>I', 0) + b'IEND' + struct.pack('>I', binascii.crc32(b'IEND') & 0xFFFFFFFF)
open('$APPDIR/share/icons/hicolor/256x256/apps/${APP_NAME}.png', 'wb').write(png)
" 2>/dev/null && HAS_ICON=1
    fi

    cat > "$APPDIR/${APP_NAME}.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=$APP_NAME
Exec=$APP_NAME
EOF
    if [[ $HAS_ICON -eq 1 ]]; then
        echo "Icon=$APP_NAME" >> "$APPDIR/${APP_NAME}.desktop"
    fi
    echo "Categories=Utility;" >> "$APPDIR/${APP_NAME}.desktop"

    LINUXDEPLOY="$PROJECT_DIR/deploy/linuxdeploy-${ARCH_NAME}.AppImage"
    QT_PLUGIN="$PROJECT_DIR/deploy/linuxdeploy-plugin-qt-${ARCH_NAME}.AppImage"

    # Allow tools to be placed in dist/ as well as deploy/
    if [[ ! -f "$LINUXDEPLOY" && -f "$DIST_DIR/linuxdeploy-${ARCH_NAME}.AppImage" ]]; then
        LINUXDEPLOY="$DIST_DIR/linuxdeploy-${ARCH_NAME}.AppImage"
    fi
    if [[ ! -f "$QT_PLUGIN" && -f "$DIST_DIR/linuxdeploy-plugin-qt-${ARCH_NAME}.AppImage" ]]; then
        QT_PLUGIN="$DIST_DIR/linuxdeploy-plugin-qt-${ARCH_NAME}.AppImage"
    fi

    if [[ ! -f "$LINUXDEPLOY" || ! -f "$QT_PLUGIN" ]]; then
        echo "WARNING: linuxdeploy tools not found for $ARCH_NAME in deploy/ or dist/. Skipping AppImage." >&2
        echo "  Download linuxdeploy-${ARCH_NAME}.AppImage and linuxdeploy-plugin-qt-${ARCH_NAME}.AppImage to produce a standalone AppImage."
        exit 0
    fi

    chmod +x "$LINUXDEPLOY" "$QT_PLUGIN"

    # Extract both AppImages to temp dirs to avoid nested AppImage/FUSE issues
    TMPDIR=$(mktemp -d)
    trap "rm -rf $TMPDIR" EXIT

    echo "Extracting linuxdeploy tools..."
    "$LINUXDEPLOY" --appimage-extract > /dev/null 2>&1
    mv squashfs-root "$TMPDIR/linuxdeploy-root"

    "$QT_PLUGIN" --appimage-extract > /dev/null 2>&1
    mv squashfs-root "$TMPDIR/plugin-root"

    # Install Qt plugin into linuxdeploy's plugin directory structure
    # (symlinks in usr/bin/ pointing to plugins/<name>/usr/bin/<name>)
    mkdir -p "$TMPDIR/linuxdeploy-root/plugins/linuxdeploy-plugin-qt/usr/bin"
    cp "$TMPDIR/plugin-root/usr/bin/linuxdeploy-plugin-qt" \
       "$TMPDIR/linuxdeploy-root/plugins/linuxdeploy-plugin-qt/usr/bin/"
    ln -sf ../../plugins/linuxdeploy-plugin-qt/usr/bin/linuxdeploy-plugin-qt \
       "$TMPDIR/linuxdeploy-root/usr/bin/linuxdeploy-plugin-qt"

    # patchelf is needed by the Qt plugin to fix RPATHs
    export PATH="$TMPDIR/plugin-root/usr/bin:$PATH"

    # Build the icon-file argument conditionally (only if icon exists)
    ICON_FILE="$APPDIR/share/icons/hicolor/256x256/apps/${APP_NAME}.png"
    ICON_ARG=""
    if [[ -f "$ICON_FILE" ]]; then
        ICON_ARG="--icon-file $ICON_FILE"
    fi

    echo "Building standalone AppImage for $ARCH_NAME..."
    "$TMPDIR/linuxdeploy-root/AppRun" \
        --appdir "$APPDIR" \
        --plugin qt \
        --desktop-file "$APPDIR/${APP_NAME}.desktop" \
        ${ICON_ARG} \
        --output appimage

    # linuxdeploy writes the AppImage to the current working directory
    mv "${APP_NAME}-${ARCH_NAME}.AppImage" "$DIST_DIR/${APP_NAME}-v${VERSION}-${ARCH_NAME}.AppImage" 2>/dev/null || true

    FINAL="$DIST_DIR/${APP_NAME}-v${VERSION}-${ARCH_NAME}.AppImage"
    if [[ -f "$FINAL" ]]; then
        chmod +x "$FINAL"
        echo "✅ AppImage created: $FINAL"
        echo "  Size: $(du -h "$FINAL" | cut -f1)"
    else
        echo "ERROR: AppImage was not created at $FINAL" >&2
        exit 1
    fi
    echo "  AppImage is suitable for standalone Linux distribution: it bundles Qt"
    echo "  libraries, plugins, QML, and project files into a single executable file."
fi
