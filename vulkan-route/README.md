# Forza Horizon 6 through Vulkan

The game's DirectX 12 goes through vkd3d-proton, FX's virtual graphics card and KosmicKrisp (Mesa's Vulkan driver on
Metal 4). Forza streams its world through tiled ("reserved") resources. Most of the problems were there.

## What went wrong, and what the patch does

| Seen in the game | Cause | In `vkd3d-proton-forza.patch` |
|---|---|---|
| Some shaders fail to build | Shading rate output, which the driver can't express | Drop that output |
| Black title screen, missing objects | Forza binds tiled buffers to CPU-visible memory. The driver only supports device-local memory there, and the tiles read as zero | Keep a device-local copy of those heaps and refresh it before every submission. Also needs `VKD3D_CONFIG=no_gpu_upload_heap` |
| Noise and glare on textures | A tiled block-compressed (BC) texture that is also shader-writable loses its contents. KosmicKrisp makes every copy destination shader-writable | Create tiled textures without the copy destination usage. KosmicKrisp's copies don't need it |
| 4x4 BC textures lose their smaller mips | Metal, see Highball's patch 0008 | Give them ordinary memory |
| Device lost about 2.5 minutes into loading | The Metal queue times out in a mapping update. Mixing shader-writable and other textures does that every time in a small test. In Forza it also happened without shader-writable ones, when small `R32_UINT` and `R8G8_UINT` textures were mapped | Give UAV textures and uncompressed textures up to 16 million pixels ordinary memory |

I don't know why Forza still hung in the last case, and I couldn't reproduce that part outside the game.

These are workarounds in the wrong place, chosen because replacing vkd3d-proton doesn't touch the installed FX app. The
proper fixes belong in the driver. [driver/](driver/README.md) builds FX's driver with the last three of these, plus Highball's
fix for the driver's memory use. Highball has them:
[0001](https://github.com/gauthierpiarrette/highball-engine/blob/main/kosmickrisp-arm64/highball/0001-sparse-host-visible.patch),
[0003](https://github.com/gauthierpiarrette/highball-engine/blob/main/kosmickrisp-arm64/highball/0003-compressed-texture-usage.patch),
[0004](https://github.com/gauthierpiarrette/highball-engine/blob/main/kosmickrisp-arm64/highball/0004-sparse-writable-texture-order.patch),
[0008](https://github.com/gauthierpiarrette/highball-engine/blob/main/kosmickrisp-arm64/highball/0008-sparse-one-block-compressed-textures.patch).
Don't use the patch on other systems: it makes tiled resources worse where they work.

## How well this is tested

- The build I tested had the same fixes plus logging. It loaded from the title screen into the world once and drove for a
  few minutes. An almost identical build did the same once. All 7 runs that had the texture fix but not the last one lost the device.
- The patch here is that version with the logging removed. It builds, but **this exact version has not been run in the game**.
- The graphics chip was often only about half busy, so I suspect processor speed and memory limit the frame rate.
  FX wanted 23-27 GB on an 18 GB Mac. The [rebuilt driver](driver/README.md) brings that down to 21-23 GB.

## Building it

Base: vkd3d-proton at `b5cecb26d2854208bb63d221357095168710c516` (the one in Proton 11.0-3), with submodules.

1. `git apply vkd3d-proton-forza.patch`
2. Build for ARM64EC with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) 20250910. The newest clang I tried failed.
   Use a Meson cross file with the `arm64ec-w64-mingw32-` tools, `x86_64-w64-mingw32-widl`, `system = 'windows'` and
   `cpu_family = 'aarch64'`, and link with `-static`.
3. The results are `libs/d3d12/d3d12.dll` and `libs/d3d12core/d3d12core.dll`.

## Setting it up

1. In FX, turn GPTK off and SSH on. Run `./install_vulkan_tool.sh` from the main folder. It adds a separate
   "Proton 11 ARM64 (Forza fix)" tool with the closing fix. Valve's Proton isn't changed.
2. In that tool, `files/lib/wine/vkd3d-proton` is a **link into Valve's Proton**. Replace the link with a real copy of
   the folder first. Then put both DLLs into its `aarch64-windows` folder.
3. Put `forza-vkd3d.sh` next to the tool's `proton` file. It holds the settings the game was tested with.
4. Forza has to start through `forza-vkd3d.sh`. I did that by changing the `exec` line in the `run` script of the tool FX
   generates (`compatibilitytools.d/steamac-d3dmetal-test/tool/run`). FX rebuilds that script when it starts with GPTK on.
   Choosing the tool in Steam and copying the settings into the launch options should also work, but I haven't tried it.

In the game: ignore the memory warning, press Return on the title screen, and give the first world load about 5 minutes.

## Driver tests

`driver-tests/run.sh` needs only the FX app, Apple's Command Line Tools and the Vulkan headers. With FX 1.12.1 on my Mac:

- `sparse_bc.c` streams tiled textures and reads them back. BC with copy destination usage: 52 of 52 wrong. Without it:
  6 of 52, all of them 4x4 with several mips. Uncompressed RGBA8: 0 of 8 wrong.
- `sparse_burst.c` maps tiles of BC and RGBA8 textures in random order. If the RGBA8 ones are shader-writable, the queue
  hangs (every run). If not, it finishes (every run).
