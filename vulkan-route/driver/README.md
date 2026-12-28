# Rebuilt graphics driver: less memory

On an 18 GB Mac, memory is what hurts this game most. In the world, FX's KosmicKrisp driver held 10.4 GB of its own
memory for about 12,000 shader programs. This folder builds the same driver with some of Highball's fixes, and puts it in a
**separate copy** of FX. The installed app isn't changed.

## Results

M3 Pro, 18 GB, macOS 27.2, FX 1.12.1, one session each:

| | FX's driver | Rebuilt, 9 GB for SteamOS | Rebuilt, 11 GB for SteamOS |
|---|---|---|---|
| Driver's own memory | 10.4 GB | 4.1 GB | 4.0 GB |
| FX in total, peak | 27.3 GB | 20.9 GB | 22.8 GB |
| Mac swap in use, peak | 11.4 GB | 6.0 GB | 7.7 GB |
| Lowest free memory in SteamOS | not recorded | 0.1 GB | 1.0 GB |
| How it ended | closed normally | crashed (FHE21) after 47 minutes | closed normally after 21 minutes |

**The memory saving is clear. A higher frame rate is not proven.** The last setup typically drew a frame in about 42 ms (24 FPS),
but hitches of around half a second pulled the average down to roughly 16 FPS in the world. FX counted 18.8 FPS for that whole session.
The drives weren't the same, so don't read these as a benchmark.

The crash came when SteamOS was almost out of memory. That is the likely cause, but I didn't see the game's own crash details.

Giving SteamOS more memory makes FX report less graphics memory (2.5 GB instead of 4.5 GB). The game used about 4.6 GB anyway.
The total is still more than 18 GB, so the Mac still swaps.

## What is in it

| Change | From | What it does |
|---|---|---|
| Share shader source text | Highball 0002 | Most likely the memory saving above; I didn't test the patches one by one |
| No shader-write usage on compressed textures | Highball 0003 | Tiled BC textures keep their contents |
| Order of writable tiled textures | Highball 0004 | The mapping hang in `sparse_burst` is gone |
| One-block BC textures | Highball 0008 | 4x4 textures keep their smaller mips |
| Cheaper barriers between encoders | `device-barriers-and-sdk.patch`, adapted from Highball 0007 | Should flush less. Effect not measured. `HB_KK_ALIAS_BARRIERS=1` brings back the old barriers |
| Builds with SDKs before 26.4 | `device-barriers-and-sdk.patch` | Looks up `supportsPlacementSparse` at run time |

Only the last patch file is here. The build script downloads the others from Highball at a fixed commit.

Driver tests (`../driver-tests/run.sh` with `DRIVER=`): all 52 compressed tiled textures are right, where FX's driver got all 52 wrong,
and the mapping test finishes in both modes. I still used it together with the vkd3d-proton patch. Whether the game runs with this
driver and without that patch is untested.

## Using it

Set up the [Vulkan route](../README.md) first. Then:

```sh
brew install pkgconf llvm spirv-llvm-translator
./build_driver.sh                    # a few minutes, about 1 GB in ~/forza-driver-build
./make_test_app.sh ~/forza-driver-build/libvulkan_kosmickrisp.dylib
```

Quit FX and open `play_forza_vulkan.command`. It turns GPTK off and gives SteamOS 11 GB, which I only tested on an 18 GB Mac.
The game compiles its shaders again the first time.

The copy shares FX's settings, SteamOS disk and log, so never run both at once. It is signed locally, not by FX's developer.
To undo it, delete `~/GPTK4/FX Forza Test.app` and `~/forza-driver-build`.

## Credits and license

The important fixes are from [Highball](https://github.com/gauthierpiarrette/highball-engine/tree/main/kosmickrisp-arm64) by Gauthier
Piarrette and contributors. The driver is Mesa's KosmicKrisp with
[FX's patches](https://github.com/fxgl/steamac/tree/v1.12.1/host/kosmickrisp). Please report problems with this build here, not to Mesa or FX.
The patch changes Mesa files, which are MIT licensed.
