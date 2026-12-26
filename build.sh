#!/bin/zsh
set -eu
cd "${0:A:h}"
arch=${1:-$(uname -m)}
case "$arch" in
    arm64|x86_64) ;;
    *) echo "Expected arm64 or x86_64" >&2; exit 2 ;;
esac
stage=$(mktemp -d "${TMPDIR:-/tmp}/PawCursor.XXXXXXXX")
trap 'if [[ "${stage:t}" == PawCursor.???????? && -d "$stage" ]]; then rm -rf -- "$stage"; fi' EXIT
app="$stage/PawCursor.app"
icons="$stage/AppIcon.iconset"
mkdir -p "$app/Contents/"{MacOS,Resources} "$icons" dist
for size in 16 32 128 256 512; do
    sips -z $size $size Assets/AppIcon.png --out "$icons/icon_${size}x${size}.png" >/dev/null
    sips -z $((size*2)) $((size*2)) Assets/AppIcon.png --out "$icons/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil -c icns "$icons" -o "$app/Contents/Resources/AppIcon.icns"
cp Resources/{index.html,cat.js,coats.js,yarn.js,desktop.js} LICENSE "$app/Contents/Resources/"
plutil -lint Info.plist
cp Info.plist "$app/Contents/"
exe="$app/Contents/MacOS/PawCursor"
xcrun --sdk macosx swiftc -O -target "$arch-apple-macosx14.0" main.swift -o "$exe"
strip -x "$exe"
xattr -cr "$app"
codesign --force --sign - "$app"
codesign --verify --strict --verbose=2 "$app"
zip="dist/PawCursor-macOS-$arch.zip"
ditto -c -k --norsrc --noextattr --keepParent "$app" "$stage/PawCursor.zip"
mv "$stage/PawCursor.zip" "$zip"
shasum -a 256 "$zip"
