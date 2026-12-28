#!/usr/bin/env python3
"""Build a separate Steam compatibility tool: Valve's Proton 11 ARM64 plus fix_thunks.py.

For FX Steam Launcher's normal graphics (Vulkan, Allow GPTK off). Run inside SteamOS, then
restart Steam and pick "Proton 11 ARM64 (Forza fix)" in the game's Compatibility settings.
Everything unchanged is a link into Valve's Proton, which is only read. Unlike apply_to_fx.py,
this survives restarts; run it again after Proton updates.

    python3 make_vulkan_tool.py            build or rebuild
    python3 make_vulkan_tool.py --remove   delete the tool

SPDX-License-Identifier: LGPL-2.1-or-later
"""
import argparse, importlib.machinery, importlib.util, os, shutil, struct, subprocess, sys, tempfile
from pathlib import Path

from apply_to_fx import BIN, COPIES, UNIX, WIN, mirror
from fix_thunks import fix

NAME, DISPLAY = "proton_11_arm64_forza_fix", "Proton 11 ARM64 (Forza fix)"
MARK = ".forza-mac-fix"
REAL = ("", "files", "files/lib", "files/lib/wine")  # real folders; what else they hold is linked


def fx_builder(path):
    """FX's own tool builder knows how to lay out a linked Proton. Use it instead of a copy."""
    loader = importlib.machinery.SourceFileLoader("fx_dxmt_tool", str(path))
    spec = importlib.util.spec_from_loader(loader.name, loader)
    module = sys.modules[loader.name] = importlib.util.module_from_spec(spec)
    loader.exec_module(module)
    return module


def build(stock, tool, fx):
    ours = {f"files/{d}": COPIES.get(d, ()) for d in (BIN, UNIX, WIN)}
    for rel in REAL:
        (tool / rel).mkdir()
        for entry in (stock / rel).iterdir():
            path = (Path(rel) / entry.name).as_posix()
            if path not in REAL and path not in ours and (rel or entry.name not in fx.SKIP):
                (tool / path).symlink_to(entry)
    for path, copies in ours.items():
        mirror(stock / path, tool / path, copies)
    total = dlls = 0
    for dll in sorted((stock / "files" / WIN).glob("*.dll")):
        try:
            data, changed, _ = fix(dll.read_bytes())
        except (ValueError, struct.error):
            continue  # not an ARM64X DLL
        if changed:
            target = tool / "files" / WIN / dll.name
            target.unlink()
            target.write_bytes(data)
            total, dlls = total + changed, dlls + 1
    if not total:
        sys.exit("Nothing to fix: this Proton already has the prologues.")
    fx.apply_fixups(stock, tool)
    shutil.copyfile(stock / "toolmanifest.vdf", tool / "toolmanifest.vdf")
    return total, dlls


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--remove", action="store_true")
    p.add_argument("--steam", type=Path, default=Path.home() / ".local/share/Steam")
    p.add_argument("--fx-builder", type=Path, default=Path("/usr/lib/steamac/steam-dxmt-tool"))
    a = p.parse_args()
    sys.dont_write_bytecode = True
    if subprocess.run(["pgrep", "-x", "wineserver"], stdout=subprocess.DEVNULL).returncode == 0:
        sys.exit("A Windows program is still running. Close the game first.")
    dest = a.steam / "compatibilitytools.d" / NAME
    if os.path.lexists(dest) and (dest.is_symlink() or not (dest / MARK).is_file()):
        sys.exit(f"{dest} was not made by this script; leaving it alone.")
    if a.remove:
        if dest.exists():
            shutil.rmtree(dest)
        print("Removed. Pick another Proton for the game in Steam.")
        return
    stock = (a.steam / "steamapps/common/Proton 11.0 (ARM64)").resolve()
    needed = ("proton", "toolmanifest.vdf", f"files/{BIN}/wine", f"files/{UNIX}/ntdll.so", f"files/{WIN}/kernel32.dll")
    if missing := [f for f in needed if not (stock / f).is_file()]:
        sys.exit(f"Proton 11.0 (ARM64) is not installed in Steam, or incomplete: {', '.join(missing)}")
    fx = fx_builder(a.fx_builder)
    # Proton must take its folder from the path it is started as, or it would use the unfixed files.
    if fx.ARGV0_BASE not in (stock / "proton").read_text():
        sys.exit("This Proton version works differently; the tool would not use the fix.")

    dest.parent.mkdir(parents=True, exist_ok=True)
    stage = Path(tempfile.mkdtemp(dir=dest.parent, prefix=".forza-fix-"))
    try:
        new = stage / "new"
        new.mkdir()
        total, dlls = build(stock, new / "tool", fx)
        (new / "compatibilitytool.vdf").write_text(
            f'"compatibilitytools" {{ "compat_tools" {{ "{NAME}" {{\n'
            f'"install_path" "tool"\n"display_name" "{DISPLAY}"\n'
            '"from_oslist" "windows"\n"to_oslist" "linux"\n} } }\n')
        (new / MARK).write_text("")
        if dest.exists():
            dest.rename(stage / "old")
        try:
            new.rename(dest)
        except OSError:
            if (stage / "old").exists():
                (stage / "old").rename(dest)
            raise
    finally:
        shutil.rmtree(stage)
    print(f'Fixed {total} thunks in {dlls} DLLs. Restart Steam, then pick "{DISPLAY}" for the game.')


if __name__ == "__main__":
    main()
