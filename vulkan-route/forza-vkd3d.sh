#!/bin/sh
# Starts the tool's Proton with the settings Forza Horizon 6 was tested with. Put it next to "proton".
# SPDX-License-Identifier: LGPL-2.1-or-later
if [ "${SteamAppId:-${STEAM_COMPAT_APP_ID:-}}" = 2483190 ]; then
    export VKD3D_DISABLE_EXTENSIONS= VKD3D_FEATURE_LEVEL=12_1 VKD3D_SHADER_MODEL=6_6
    # no_gpu_upload_heap is needed: the driver can't back tiled buffers with CPU-visible memory
    export VKD3D_CONFIG=no_staggered_submit,no_gpu_upload_heap
fi
exec "${0%/*}/proton" "$@"
