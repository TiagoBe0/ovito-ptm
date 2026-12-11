#!/usr/bin/env bash
set -euo pipefail

app=$1
target_version=$2
script_dir=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

package="$work/package"
mkdir -p "$package" dist
ditto "$app" "$package/Kink.app"
app="$package/Kink.app"

python3 "$script_dir/verify_bundle.py" "$app" "$target_version"
target_version=$(python3 - "$app/Contents/Info.plist" <<'PYPLIST'
import plistlib
import sys
with open(sys.argv[1], "rb") as plist:
    print(plistlib.load(plist)["LSMinimumSystemVersion"])
PYPLIST
)
# install_name_tool in BundleUtilities changes signatures. Use a local ad hoc
# signature for ARM64 testing. Developer ID signing is a later release step.
codesign --force --deep --sign - "$app"
codesign --verify --deep --strict "$app"

cp LICENSE*.txt "$package/"
cp src/kink/gui/desktop/resources/fonts/OFL.txt "$package/"
cat > "$package/LEEME.txt" <<README
Kink para Apple Silicon · compilación interna
Objetivo de esta compilación: macOS $target_version.
Abrí Kink.app con doble clic desde Finder.
Este paquete de CI tiene firma local y está pendiente de notarización.
Commit: ${GITHUB_SHA:-$(git rev-parse HEAD)}
README

revision=${GITHUB_SHA:-$(git rev-parse HEAD)}
archive_name="Kink-macos-arm64-${revision:0:12}.zip"
ditto -c -k --sequesterRsrc "$package" "$work/$archive_name"
unzip -tq "$work/$archive_name"
extracted="$work/ZIP extraído"
ditto -x -k "$work/$archive_name" "$extracted"
codesign --verify --deep --strict "$extracted/Kink.app"

exe="$extracted/Kink.app/Contents/MacOS/Kink"
mkdir -p "$work/clean-user/tmp"
for selftest in dxa-selftest delaunay-vacancy-selftest voronoi-selftest video-selftest; do
    env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin HOME="$work/clean-user" \
        TMPDIR="$work/clean-user/tmp" QT_QPA_PLATFORM=offscreen "$exe" --nogui "--$selftest"
done

mv "$work/$archive_name" dist/
(cd dist && shasum -a 256 "$archive_name" > "$archive_name.sha256")
