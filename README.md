# Forza Horizon 6 on Apple silicon Macs with FX Steam Launcher

**Status: it runs with correct graphics, but slowly.** On a MacBook Pro M3 Pro with 18 GB, the game loads,
the garage and the open world look right, and you can drive. Expect about 17-24 FPS standing still and
10-14 FPS while driving at 1280x800 on low settings, with pauses of several seconds.

**New: a [rebuilt graphics driver](vulkan-route/driver/README.md)** cuts the driver's own memory from 10.4 to about 4 GB.
With more memory for SteamOS, a typical frame took about 42 ms (24 FPS), but half-second hitches remain and 18 GB is still not enough.

![A GT-R in Forza Horizon 6, running on an M3 Pro](vulkan-route/road.jpg)

Tested on one Mac only: M3 Pro (18 GB), macOS 27.2, FX Steam Launcher 1.12.1, Proton 11.0-3 (ARM64).

There are two routes here:

| Route | Graphics path | Result |
|---|---|---|
| **[Vulkan](vulkan-route/README.md)** (GPTK off) | patched vkd3d-proton, then FX's KosmicKrisp driver | **Runs, correct graphics** |
| [D3DMetal](#the-older-d3dmetal-route) (GPTK on) | Apple's Game Porting Toolkit 4 beta 4 | Black screen after the first world load |

Both need the closing fix below. The Vulkan route is a set of files and notes for people who are comfortable
building things themselves, not an installer.

If you just want to play, also look at [Highball](https://github.com/gauthierpiarrette/highball). It runs this
game too and fixed the same driver problems in the driver itself. I haven't tried the app, but the rebuilt driver here
uses four of its fixes.

## How the closing fix works

The linker builds forwarded x64 exports in ARM64X DLLs as a bare `jmp *__imp_x(%rip)`. Wine's x86_64
builds put a harmless `lea 0(%rsp),%rsp` in front. Some games look at how these functions start, and a
bare jump looks like a hook. In Proton 11.0-3 ARM64, `fix_thunks.py` adds the usual start to 2,254
functions in 30 DLLs.

If the last function in `.text` grows, the section's recorded size has to grow too. Otherwise the call
crashes with a DEP access violation, because FEX won't run code past the recorded end.

It works on copies inside FX's own D3DMetal tool. It doesn't change Forza's files, Valve's Proton or the
installed FX app. The proper fix belongs in Wine's `winebuild`, so that this script isn't needed.

## The older D3DMetal route

With these fixes the game stops closing by itself, reaches the title screen and menus, signs in to Xbox and gets
through the first world load. After that it shows a black screen. Tested with D3DMetal from GPTK 4 beta 4.

### What works

| Problem | Cause | Fix here | Evidence |
|---|---|---|---|
| Game closes silently during the splash screens | Proton ARM64's DLLs are missing a function prologue that x86_64 Wine has | `fix_thunks.py` | Closed in every earlier try. In 3 runs with the final fix it never closed that way; the longest ran 32 minutes |
| GPU page faults while loading, then loading never ends | D3DMetal's Metal 4 path | `D3DM_MTL4=0` | 4 GPU fault reports in one run with Metal 4, none in 2 runs without |
| "Video Card Crash", FHC20 | FX reports a lost graphics card when a job takes over 30 seconds | `make_helper.py` (300 seconds) | Happened once at 30 s, not in the one run at 300 s |
| Graphics helper killed: "Code Signature Invalid" | FX's helper isn't signed to run generated code, which GPTK 4 seems to need | `make_helper.py` | Has not happened since re-signing |
| Black picture with sound at startup | Known FX issue with GPTK 4 beta 4 | `DMN_TEST_NPT_POOL=1` (FX's own setting) | Picture appeared |

These are small numbers of runs, so treat the causes as likely, not proven.

### What doesn't work

- **Black, silent screen after the first world load.** Cause unknown. The game keeps running.
- The title screen video is black. The music plays, and Enter works.
- Memory is very tight on an 18 GB Mac. The first load takes 10 minutes or more.
- The game shows warnings FH401 (memory) and FH302 (driver version). "Ignore Warning" gets past them.

### How to use it

You need your own copy of the game, FX 1.12.1, and Game Porting Toolkit 4 from
[Apple](https://developer.apple.com/games/game-porting-toolkit/). None of those are included here.

One-time setup:

1. Copy `D3DMetal.framework` from Apple's download to `~/GPTK4/`.
2. Tell FX where it is. In FX 1.12.1 the folder picker wouldn't let me select it, so set it in Terminal:
   ```sh
   defaults write es.fxgam.steamac gptkFramework "$HOME/GPTK4/D3DMetal.framework"
   defaults write es.fxgam.steamac gptk -bool true
   ```
3. Make the patched helper: `python3 make_helper.py ~/GPTK4/fx-helper-1.12.1-300s`
4. In FX's settings, turn on SSH under Advanced.

Every time:

1. Quit FX, then open `play_forza.command`.
2. When Steam appears, run `./install_fix.sh`. FX rebuilds its files whenever Steam starts, which removes the fix.
3. Press Play. At the black title screen, press Enter.

To undo everything: quit FX, delete `~/GPTK4/fx-helper-1.12.1-300s`, turn off Allow GPTK and SSH in
FX's settings, and open FX normally.

## Risks

- This changes Wine and FX's helper, not the game, but I can't promise how online services will treat it.
- The rebuilt driver runs in a locally signed copy of FX, not the developer's signed app.
- The Vulkan route replaces the DirectX 12 translation of a separate Proton copy. Online play worked in my short
  tests, but that is no guarantee.
- `make_helper.py` signs its copy with fewer protections than FX's original. Only use it for this.
- Everything here is tied to the versions above.

## Credits

- [TimmyTurner51/fh6-wine-fex](https://github.com/TimmyTurner51/fh6-wine-fex) found the prologue problem
  and wrote the `winebuild` patch that `fix_thunks.py` is ported from.
- [Highball](https://github.com/gauthierpiarrette/highball-engine/tree/main/kosmickrisp-arm64) by Gauthier Piarrette
  and contributors had already found and fixed the sparse texture problems in KosmicKrisp, and dropped the shading
  rate output in vkd3d-proton. I had some of these patches at hand while working on mine. The rebuilt driver downloads and
  uses four of them, and adapts part of a fifth.
- FX Steam Launcher, Wine, Proton, vkd3d-proton, Mesa and FEX.
- Debugged and written with help from Claude Code.

Not affiliated with Microsoft, Playground Games, Apple, Valve or FX.
Licensed under LGPL-2.1-or-later. See [LICENSE](LICENSE).
