#!/bin/zsh
# Starts FX Steam Launcher 1.12.1 with GPTK 4 and the patched graphics helper.
# The installed app is not changed.
# SPDX-License-Identifier: LGPL-2.1-or-later
APP="/Applications/FX Steam Launcher.app"
G="${GPTK_DIR:-$HOME/GPTK4}"                 # folder that holds D3DMetal.framework
HELPER="$G/fx-helper-1.12.1-300s/virgl_render_server"   # made by make_helper.py
V=$(/usr/bin/plutil -extract CFBundleShortVersionString raw "$APP/Contents/Info.plist")
if [[ "$V" != "1.12.1" ]]; then
  echo "FX is version $V, but this helper was made for 1.12.1. Open FX normally instead."; exit 1
fi
if /usr/bin/pgrep -qx steamac-vm; then
  echo "FX is already open. Shut down SteamOS, quit FX with Cmd+Q, then run this again."; exit 1
fi
[[ -d "$G/D3DMetal.framework" ]] || { echo "D3DMetal.framework is not in $G. See the README."; exit 1; }
/usr/bin/codesign --verify --strict "$HELPER" || { echo "The helper is missing or damaged. Run make_helper.py."; exit 1; }
SETTINGS=(
  --env RENDER_SERVER_EXEC_PATH="$HELPER"
  --env DMN_TEST_NPT_POOL=1        # FX's own opt-in fix for a black picture with GPTK 4 beta 4 (FX PR 199)
  --env D3DM_MTL4=0                # D3DMetal's older Metal path; the Metal 4 path had GPU page faults
  # Report an Intel Arc A750. This was on in every run described in the README, but it did not
  # fix anything on its own and may be unnecessary.
  --env D3DM_VENDOR_ID=0x8086
  --env D3DM_DEVICE_ID=0x56a1
  --env "D3DM_DEVICE_DESCRIPTION=Intel(R) Arc(TM) A750 Graphics"
)
/usr/bin/open "${SETTINGS[@]}" -a "$APP" --args --gptk "$G/D3DMetal.framework" && echo "FX is starting. You can close this window."
