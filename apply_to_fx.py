#!/usr/bin/env python3
"""Apply fix_thunks.py to the D3DMetal Proton tool that FX Steam Launcher stages in SteamOS.

Run inside SteamOS, with no Windows game open. Valve's Proton is only read, never changed.
FX rebuilds its tool whenever Steam starts, which removes this fix; run it again then.

    python3 apply_to_fx.py            apply
    python3 apply_to_fx.py --undo     put FX's original links back

SPDX-License-Identifier: LGPL-2.1-or-later
"""
import argparse, shutil, struct, subprocess, sys, tempfile
from pathlib import Path

from fix_thunks import fix

STEAM = Path.home() / ".local/share/Steam"
TOOL = STEAM / "compatibilitytools.d/steamac-d3dmetal-test/tool"
BIN, UNIX, WIN = "bin-arm64", "lib/wine/aarch64-unix", "lib/wine/aarch64-windows"
# Wine finds its DLLs next to the real path of these files. As links they would lead
# straight back to the unfixed DLLs, so they have to be copies.
COPIES = {BIN: ("wine", "wineserver"), UNIX: ("wine", "wine-preloader", "ntdll.so")}


def mirror(source, target, copies=()):
    target.mkdir(parents=True)
    for entry in source.iterdir():
        if entry.name in copies:
            shutil.copy2(entry, target / entry.name)
        else:
            (target / entry.name).symlink_to(entry)


def swap(new, old, trash):
    old.rename(trash)
    try:
        new.rename(old)
    except OSError:
        trash.rename(old)
        raise


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--undo", action="store_true")
    p.add_argument("--tool", type=Path, default=TOOL, help="staged tool folder")
    a = p.parse_args()
    files = a.tool / "files"
    if not (a.tool / ".steamac-d3dmetal-ready").is_file() or not (a.tool / "proton").is_symlink():
        sys.exit(f"FX's D3DMetal tool is not staged at {a.tool}. Is Allow GPTK on in FX?")
    if subprocess.run(["pgrep", "-x", "wineserver"], stdout=subprocess.DEVNULL).returncode == 0:
        sys.exit("A Windows program is still running. Close the game first.")
    stock = (a.tool / "proton").resolve().parent / "files"
    if stock == files.resolve() or not all((stock / d).is_dir() for d in (BIN, UNIX, WIN)):
        sys.exit(f"Unexpected Proton layout: {stock}")

    # A sibling of the tool is on the same filesystem, so the swaps are plain renames.
    with tempfile.TemporaryDirectory(dir=a.tool.parent, prefix=".thunkfix-") as tmp:
        tmp = Path(tmp)
        new, total, dlls = tmp / "new", 0, 0
        new.mkdir()
        for d in (BIN, UNIX, WIN):
            (new / d).parent.mkdir(parents=True, exist_ok=True)
            if a.undo:
                (new / d).symlink_to(stock / d)
            else:
                mirror(stock / d, new / d, COPIES.get(d, ()))
        if not a.undo:
            for dll in sorted((stock / WIN).glob("*.dll")):
                try:
                    data, changed, _ = fix(dll.read_bytes())
                except (ValueError, struct.error):
                    continue  # not an ARM64X DLL
                if changed:
                    (new / WIN / dll.name).unlink()
                    (new / WIN / dll.name).write_bytes(data)
                    total, dlls = total + changed, dlls + 1
            if not total:
                sys.exit("Nothing to fix: this Proton already has the prologues.")
        for i, d in enumerate((BIN, UNIX, WIN)):
            swap(new / d, files / d, tmp / f"old{i}")
    print("Undone." if a.undo else f"Fixed {total} thunks in {dlls} DLLs. Restarting Steam or FX removes the fix.")


if __name__ == "__main__":
    main()
