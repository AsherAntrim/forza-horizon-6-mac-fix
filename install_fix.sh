#!/bin/bash
# Mac side: copy the closing fix into the running SteamOS and apply it.
# Needs SSH turned on in FX (Settings, Advanced). It asks for the SSH password FX shows there.
# Run it after every start of FX, before pressing Play.
# SPDX-License-Identifier: LGPL-2.1-or-later
set -euo pipefail
cd "$(dirname "$0")"
COPYFILE_DISABLE=1 tar -cf - fix_thunks.py apply_to_fx.py | ssh -p "${FX_SSH_PORT:-2222}" steamos@127.0.0.1 '
  mkdir -p /tmp/fxfix && tar -C /tmp/fxfix -xf - 2>/dev/null
  # Steam runs short Windows helper programs while it starts, so try for a minute.
  for i in $(seq 1 30); do
    python3 -B /tmp/fxfix/apply_to_fx.py && exit 0
    sleep 2
  done
  exit 1'
