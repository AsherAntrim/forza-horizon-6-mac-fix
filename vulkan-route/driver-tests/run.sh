#!/bin/zsh
# Runs both driver tests against FX's KosmicKrisp. They only use the graphics chip for a few seconds.
#   VULKAN_HEADERS=/path/to/Vulkan-Headers/include ./run.sh
# SPDX-License-Identifier: LGPL-2.1-or-later
cd "${0:A:h}"
DRIVER=${DRIVER:-/Applications/FX Steam Launcher.app/Contents/Frameworks/libvulkan_kosmickrisp.dylib}
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
for t in sparse_bc sparse_burst; do
  clang -w -O1 -I"${VULKAN_HEADERS:-/opt/homebrew/include}" $t.c -o "$T/$t" || exit 1
done
echo "== block-compressed sparse images, TRANSFER_DST usage"; "$T/sparse_bc" "$DRIVER" 60 1 2>/dev/null | tail -7
echo "== the same without TRANSFER_DST usage"; NODST=1 "$T/sparse_bc" "$DRIVER" 60 1 2>/dev/null | tail -7
for w in 0 1; do
  echo "== mapping updates, uncompressed images shader-writable: $w"
  "$T/sparse_burst" "$DRIVER" 200 1 1 $w 2>"$T/err" & p=$!
  for i in {1..20}; do kill -0 $p 2>/dev/null || break; sleep 1; done
  kill -0 $p 2>/dev/null && { echo "queue hangs"; kill -9 $p; }
  wait $p 2>/dev/null; grep -E "outcome=" "$T/err" | head -1 | cut -c1-200
done
exit 0
