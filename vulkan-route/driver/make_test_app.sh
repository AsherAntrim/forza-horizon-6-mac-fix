#!/bin/zsh
# Makes a separate copy of FX that uses the rebuilt driver. The installed app isn't changed.
#   ./make_test_app.sh /path/to/libvulkan_kosmickrisp.dylib [new app]
# SPDX-License-Identifier: LGPL-2.1-or-later
set -e
SRC="/Applications/FX Steam Launcher.app"; LIB=$1; APP=${2:-$HOME/GPTK4/FX Forza Test.app}
[ -f "$LIB" ] || { echo "usage: $0 driver.dylib [new app]"; exit 1; }
[ -e "$APP" ] && { echo "$APP already exists. Move it away first."; exit 1; }
V=$(defaults read "$SRC/Contents/Info" CFBundleShortVersionString)
[ "$V" = 1.12.1 ] || { echo "This is for FX 1.12.1, not $V."; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
codesign -d --entitlements - --xml "$SRC" > "$T/ent.plist" 2>/dev/null
mkdir -p "${APP:h}"; cp -c -R "$SRC" "$APP"
cp "$LIB" "$APP/Contents/Frameworks/libvulkan_kosmickrisp.dylib"
codesign --force -s - "$APP/Contents/Frameworks/libvulkan_kosmickrisp.dylib"
codesign --force -s - --entitlements "$T/ent.plist" "$APP"
codesign --verify --strict "$APP" && echo "Made $APP"
