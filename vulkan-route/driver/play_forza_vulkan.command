#!/bin/zsh
# Starts the test copy with GPTK off and 11 GB for SteamOS (tested on an 18 GB Mac).
# SPDX-License-Identifier: LGPL-2.1-or-later
if /usr/bin/pgrep -qx steamac-vm; then
  echo "FX is already open. Shut down SteamOS and quit FX first."; exit 1
fi
/usr/bin/open -a "$HOME/GPTK4/FX Forza Test.app" --args --no-gptk --no-crash-reports --perf-stats --mem 11264
