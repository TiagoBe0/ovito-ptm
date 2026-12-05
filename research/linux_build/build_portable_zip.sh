#!/usr/bin/env bash
# Builds a portable OVITO folder + zip from an already compiled build directory, without linuxdeploy.
#
#   bash research/linux_build/build_portable_zip.sh <build dir> <output dir> <name>
#
# Run from the repository root. Result: <output dir>/<name>/ and <output dir>/<name>.zip; start it with
# <name>/ovito. The launcher puts the bundled libraries on LD_LIBRARY_PATH and points Qt at the bundled plugins.
# Not bundled: glibc, libstdc++/libgcc_s, OpenGL/EGL/DRM, X11/xcb core, fontconfig/freetype/harfbuzz; these come from
# the target system, which needs glibc >= 2.39 and GCC 13's libstdc++ (Ubuntu 24.04 or newer).
# The ML plugins are left out: built without LibTorch they return zeros without an error.
set -euo pipefail

BUILD_DIR=$(realpath "$1")
OUT_DIR=$(realpath -m "$2")
NAME=$3
HERE=$(dirname "$(realpath "$0")")
REPO=$(realpath "$HERE/../..")
PKG="$OUT_DIR/$NAME"

rm -rf "$PKG" "$OUT_DIR/$NAME.zip"
mkdir -p "$OUT_DIR"
cmake --install "$BUILD_DIR" --prefix "$PKG" > /dev/null
rm -f "$PKG"/lib/ovito/plugins/MLPlugin*.so "$PKG"/lib/ovito/plugins/MLTrainingPlugin*.so

# Qt plugins: X11 (also under XWayland) and offscreen platforms, GLX integration, SVG icons and image formats.
QT_PLUGIN_DIR=$(qmake6 -query QT_INSTALL_PLUGINS 2>/dev/null || echo /usr/lib/x86_64-linux-gnu/qt6/plugins)
for p in platforms/libqxcb.so platforms/libqoffscreen.so xcbglintegrations/libqxcb-glx-integration.so \
         iconengines/libqsvgicon.so imageformats/libqsvg.so imageformats/libqjpeg.so imageformats/libqgif.so \
         imageformats/libqico.so tls/libqopensslbackend.so \
         platforminputcontexts/libcomposeplatforminputcontextplugin.so; do
    mkdir -p "$PKG/plugins/$(dirname "$p")"
    cp "$QT_PLUGIN_DIR/$p" "$PKG/plugins/$p"
done

# Libraries provided by the target system (as in the AppImage excludelist).
EXCLUDE='^(ld-linux.*|libc|libm|libdl|libpthread|librt|libresolv|libutil|libstdc\+\+|libgcc_s|libGL|libGLX|libEGL|libGLdispatch|libOpenGL|libdrm|libgbm|libX11|libX11-xcb|libxcb|libxcb-dri2|libxcb-dri3|libxcb-glx|libxcb-present|libXau|libXdmcp|libXext|libXrender|libfontconfig|libfreetype|libharfbuzz|libICE|libSM|libasound|libz|libexpat|libuuid)\.so'

mkdir -p "$PKG/lib/deps"
LIBPATH="$PKG/lib/ovito:$PKG/lib/ovito/plugins"
mapfile -d '' ELFS < <(find "$PKG/bin" "$PKG/lib/ovito" "$PKG/plugins" -type f \( -name '*.so*' -o -perm -u+x \) -print0)
LD_LIBRARY_PATH="$LIBPATH" ldd "${ELFS[@]}" 2>/dev/null | awk '/=> \// {print $1, $3}' | sort -u |
while read -r soname path; do
    case "$path" in "$PKG"/*) continue ;; esac
    if [[ "$soname" =~ $EXCLUDE ]]; then continue; fi
    [ -e "$PKG/lib/deps/$soname" ] || cp -L "$path" "$PKG/lib/deps/$soname"
done
if LD_LIBRARY_PATH="$LIBPATH:$PKG/lib/deps" ldd "${ELFS[@]}" 2>/dev/null | grep -q 'not found'; then
    echo "ERROR: unresolved libraries:"; LD_LIBRARY_PATH="$LIBPATH:$PKG/lib/deps" ldd "${ELFS[@]}" | grep 'not found' | sort -u
    exit 1
fi

cat > "$PKG/ovito" <<'EOF'
#!/usr/bin/env bash
HERE=$(dirname "$(readlink -f "$0")")
export LD_LIBRARY_PATH="$HERE/lib/ovito:$HERE/lib/ovito/plugins:$HERE/lib/deps${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$HERE/plugins"
# The bundled Qt only has the xcb and offscreen platform plugins; Wayland sessions run xcb through XWayland.
case "${QT_QPA_PLATFORM:-}" in offscreen*|minimal*) ;; *) export QT_QPA_PLATFORM=xcb ;; esac
exec "$HERE/bin/ovito" "$@"
EOF
chmod +x "$PKG/ovito"

cp "$HERE/package/LEEME_portable.txt" "$PKG/LEEME.txt"
{
    echo "commit $(git -C "$REPO" rev-parse HEAD)$([ -z "$(git -C "$REPO" status --porcelain -- src)" ] || echo ' + cambios sin commitear en src/')"
    echo "fecha del paquete $(date -I)"
} > "$PKG/VERSION.txt"

# The packaged build must start and pass the GUI editors self-test with a clean environment.
env -i HOME="$(mktemp -d)" PATH=/usr/bin:/bin QT_QPA_PLATFORM=offscreen "$PKG/ovito" --gui-editors-selftest particles 2>&1 |
    grep -q "ALL PASSED" || { echo "ERROR: GUI self-test of the package failed"; exit 1; }

(cd "$OUT_DIR" && zip -qr -y "$NAME.zip" "$NAME")
ls -la "$OUT_DIR/$NAME.zip"
