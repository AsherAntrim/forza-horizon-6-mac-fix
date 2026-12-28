#!/bin/zsh
# Builds FX 1.12.1's KosmicKrisp driver with four of Highball's fixes and device-barriers-and-sdk.patch.
#   ./build_driver.sh [work folder]          fetch, patch and build
#   PREPARE_ONLY=1 ./build_driver.sh ...     fetch and patch only
# Needs: brew install pkgconf llvm spirv-llvm-translator, Python 3.10+, Xcode Command Line Tools, about 1 GB.
# SPDX-License-Identifier: LGPL-2.1-or-later
set -e -o pipefail
HERE=${0:A:h}; W=${1:-$HOME/forza-driver-build}; mkdir -p "$W"; W=${W:A}
MESA=959338a325b2ef29977b68cd67fd34df39a97093
FX=b131bc3aa9128cbcae8657ec46d5e4981a405d95        # steamac v1.12.1
HB=e41ead0b3f99e7f829b7f33da8d1d52a95459653        # highball-engine
JOBS=${JOBS:-5}

fetch() { # folder url commit
  [ -d "$1/.git" ] || { git init -q "$1"; git -C "$1" remote add origin "$2"; }
  git -C "$1" cat-file -e "$3^{commit}" 2>/dev/null || git -C "$1" fetch -q --depth 1 origin "$3"
  git -C "$1" checkout -q -f --detach "$3"
}
echo "Fetching sources"
fetch "$W/fx" https://github.com/fxgl/steamac.git $FX & a=$!
fetch "$W/highball" https://github.com/gauthierpiarrette/highball-engine.git $HB & b=$!
fetch "$W/mesa" https://gitlab.freedesktop.org/mesa/mesa.git $MESA & c=$!
wait $a; wait $b; wait $c
git -C "$W/mesa" clean -q -fdx

echo "Patching"
for p in "$W"/fx/host/kosmickrisp/patches/*.patch; do
  git -C "$W/mesa" apply --whitespace=nowarn "$p" || { echo "failed: $p"; exit 1; }
done
# Highball's patches are made against a slightly different tree, so these need patch's looser matching.
for p in "$W"/highball/kosmickrisp-arm64/highball/{0002,0003,0004,0008}-*.patch "$HERE/device-barriers-and-sdk.patch"; do
  patch -d "$W/mesa" -p1 -s --no-backup-if-mismatch < "$p" || { echo "failed: $p"; exit 1; }
done
[ -n "$PREPARE_ONLY" ] && exit 0

[ -x "$W/venv/bin/meson" ] || { python3 -m venv "$W/venv"; "$W/venv/bin/pip" -q install mako==1.3.10 pyyaml==6.0.3 packaging==25.0 meson ninja; }
common=(--buildtype=release -Db_ndebug=true -Dgallium-drivers= -Dopengl=false -Dglx=disabled -Degl=disabled -Dgbm=disabled -Dzstd=disabled)

echo "Building the shader compiler tools"
( export PATH="$W/venv/bin:$PATH:$(brew --prefix llvm)/bin"
  [ -d "$W/b-clc" ] || meson setup "$W/b-clc" "$W/mesa" --prefix="$W/clc" $common -Dplatforms= -Dvulkan-drivers= \
    -Dllvm=enabled -Dshared-llvm=enabled -Dmesa-clc=enabled -Dinstall-mesa-clc=true \
    -Dprecomp-compiler=enabled -Dinstall-precomp-compiler=true
  ninja -j$JOBS -C "$W/b-clc" install ) > "$W/clc.log" 2>&1 || { tail -20 "$W/clc.log"; exit 1; }

echo "Building the driver"
( export PATH="$W/clc/bin:$W/venv/bin:$PATH" MACOSX_DEPLOYMENT_TARGET=26.0
  [ -d "$W/b-driver" ] || meson setup "$W/b-driver" "$W/mesa" $common -Dsteamac-tests="$W/fx/host/kosmickrisp/test" \
    -Dplatforms=macos -Dvulkan-drivers=kosmickrisp -Dexpat=disabled -Dllvm=disabled -Dspirv-tools=disabled \
    -Dmesa-clc=system -Dprecomp-compiler=enabled --prefer-static
  ninja -j$JOBS -C "$W/b-driver"
  meson test -C "$W/b-driver" --suite steamac --num-processes 1 --print-errorlogs ) > "$W/driver.log" 2>&1 || { tail -20 "$W/driver.log"; exit 1; }

OUT="$W/libvulkan_kosmickrisp.dylib"
cp "$W/b-driver/src/kosmickrisp/vulkan/libvulkan_kosmickrisp.dylib" "$OUT"
install_name_tool -id @rpath/libvulkan_kosmickrisp.dylib "$OUT" 2>/dev/null
codesign --force -s - "$OUT"
echo "Done: $OUT"
