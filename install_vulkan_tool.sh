#!/bin/bash
# Mac side: build the "Proton 11 ARM64 (Forza fix)" tool in the running SteamOS.
# Needs SSH on in FX (Settings, Advanced). Once is enough; add --remove to delete the tool.
set -euo pipefail
cd "$(dirname "$0")"
[[ $# -eq 0 || "$*" == --remove ]] || { echo "usage: $0 [--remove]"; exit 1; }
COPYFILE_DISABLE=1 tar -cf - fix_thunks.py apply_to_fx.py make_vulkan_tool.py | ssh -p "${FX_SSH_PORT:-2222}" steamos@127.0.0.1 "
  mkdir -p /tmp/fxvk && tar -C /tmp/fxvk -xf - && python3 -B /tmp/fxvk/make_vulkan_tool.py $*"
