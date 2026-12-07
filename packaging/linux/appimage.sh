#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -eu

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
VERSION=${VERSION:-$(sed -n 's/^VERSION = //p' "$ROOT/app/64rpm.pro" | head -1)}
VERSION=${VERSION:-1.0.0}
MACHINE=$(uname -m)
case "$MACHINE" in
    x86_64|amd64) ARCH=x86_64 ;;
    aarch64|arm64) ARCH=aarch64 ;;
    *) echo "unsupported architecture: $MACHINE" >&2; exit 1 ;;
esac

TOOLS="$ROOT/dist/appimage-tools-$ARCH"
APPDIR="$ROOT/dist/AppDir-$ARCH"
OUT="$ROOT/dist/64rpm-$VERSION-$ARCH.AppImage"
BASE=https://github.com

fetch() {
    url=$1
    dest=$2
    if [ ! -x "$dest" ]; then
        mkdir -p "$(dirname "$dest")"
        curl -fL --retry 3 -o "$dest" "$url"
        chmod +x "$dest"
    fi
}

if [ ! -x "$ROOT/app/build/rpm64-editor" ]; then
    echo "build the editor first: make app" >&2
    exit 1
fi

fetch "$BASE/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-$ARCH.AppImage" \
      "$TOOLS/linuxdeploy-$ARCH.AppImage"
fetch "$BASE/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-$ARCH.AppImage" \
      "$TOOLS/linuxdeploy-plugin-qt-$ARCH.AppImage"
fetch "$BASE/AppImage/appimagetool/releases/download/continuous/appimagetool-$ARCH.AppImage" \
      "$TOOLS/appimagetool-$ARCH.AppImage"

ln -sf "linuxdeploy-plugin-qt-$ARCH.AppImage" "$TOOLS/linuxdeploy-plugin-qt"
ln -sf "appimagetool-$ARCH.AppImage" "$TOOLS/appimagetool"

rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" \
         "$APPDIR/usr/share/64rpm/engine/runtime/src" \
         "$APPDIR/usr/share/64rpm/engine/runtime/include" \
         "$APPDIR/usr/share/64rpm/engine/runtime/assets" \
         "$APPDIR/usr/share/64rpm/engine/tools" \
         "$APPDIR/usr/share/64rpm/engine/docker" \
         "$APPDIR/usr/share/64rpm/engine/docs" \
         "$APPDIR/usr/share/applications" \
         "$APPDIR/usr/share/icons/hicolor/512x512/apps" \
         "$APPDIR/usr/share/doc/64rpm"

install -m755 "$ROOT/app/build/rpm64-editor" "$APPDIR/usr/bin/rpm64-editor"
ENGINE="$APPDIR/usr/share/64rpm/engine"
cp "$ROOT/runtime/Makefile" "$ENGINE/runtime/"
cp "$ROOT/runtime/src/main.c" "$ROOT/runtime/src/release.h" "$ENGINE/runtime/src/"
cp "$ROOT/runtime/include/rpm64.h" "$ENGINE/runtime/include/"
cp "$ROOT/runtime/assets/font.ttf" "$ROOT/runtime/assets/LICENSE-FiraSans.txt" "$ENGINE/runtime/assets/"
cp "$ROOT/tools/pack.py" "$ENGINE/tools/"
cp "$ROOT/docker/Dockerfile" "$ENGINE/docker/"
cp "$ROOT/docs/PLUGIN_ABI.md" "$ROOT/docs/USER_GUIDE.md" "$ROOT/docs/PACKAGING.md" \
   "$ROOT/docs/BUILDING.md" "$ROOT/docs/PLAN.md" "$ROOT/docs/RELEASE_NOTES.md" "$ENGINE/docs/"
cp "$ROOT/packaging/64rpm.desktop" "$APPDIR/usr/share/applications/64rpm.desktop"
cp "$ROOT/packaging/64rpm.png" "$APPDIR/usr/share/icons/hicolor/512x512/apps/64rpm.png"
cp "$ROOT/LICENSE" "$APPDIR/usr/share/doc/64rpm/LICENSE"
cp -r "$ROOT/packaging/licenses" "$APPDIR/usr/share/doc/64rpm/"

cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
here=$(dirname "$(readlink -f "$0")")
exec "$here/usr/bin/rpm64-editor" "$@"
EOF
chmod +x "$APPDIR/AppRun"

QMAKE=$(command -v qmake6 || command -v qmake)
export QMAKE
export QML_SOURCES_PATHS="$ROOT/app/qml"
PLUGIN_DIR=$("$QMAKE" -query QT_INSTALL_PLUGINS)
WAYLAND_PLUGINS=""
for plugin in libqwayland.so libqwayland-egl.so libqwayland-generic.so; do
    if [ -f "$PLUGIN_DIR/platforms/$plugin" ]; then
        WAYLAND_PLUGINS="${WAYLAND_PLUGINS:+$WAYLAND_PLUGINS;}$plugin"
    fi
done
if [ -n "$WAYLAND_PLUGINS" ]; then
    export EXTRA_PLATFORM_PLUGINS="$WAYLAND_PLUGINS"
fi
export PATH="$TOOLS:$PATH"
export APPIMAGE_EXTRACT_AND_RUN=1
export NO_STRIP=1

"$TOOLS/linuxdeploy-$ARCH.AppImage" \
    --appdir "$APPDIR" \
    --executable "$APPDIR/usr/bin/rpm64-editor" \
    --desktop-file "$ROOT/packaging/64rpm.desktop" \
    --icon-file "$ROOT/packaging/64rpm.png"

"$TOOLS/linuxdeploy-plugin-qt-$ARCH.AppImage" \
    --appdir "$APPDIR" \
    --exclude-library=libqsqlibase.so \
    --exclude-library=libqsqlmysql.so \
    --exclude-library=libqsqlpsql.so \
    --exclude-library=libqsqlodbc.so \
    --exclude-library=libqsqlmimer.so

# linuxdeploy-plugin-qt skips the Wayland client buffer integrations, so the
# bundled Qt cannot create a surface on Wayland and dies during GL setup.
if [ -d "$PLUGIN_DIR/wayland-graphics-integration-client" ]; then
    mkdir -p "$APPDIR/usr/plugins/wayland-graphics-integration-client"
    cp "$PLUGIN_DIR"/wayland-graphics-integration-client/*.so \
       "$APPDIR/usr/plugins/wayland-graphics-integration-client/"
fi

ARCH="$ARCH" "$TOOLS/appimagetool-$ARCH.AppImage" "$APPDIR" "$OUT"
echo "wrote $OUT"
