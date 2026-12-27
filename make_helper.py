#!/usr/bin/env python3
"""Make a patched, re-signed copy of FX Steam Launcher 1.12.1's graphics helper.

The installed app is only read. The copy differs in two ways:
 1. A drawing job may take 300 seconds instead of 30 before FX tells the game that the
    graphics card is lost. A first load can spend minutes converting shaders.
 2. It is signed on this Mac with permission to run generated code, which GPTK 4 needs.

    python3 make_helper.py OUTPUT_FOLDER

SPDX-License-Identifier: LGPL-2.1-or-later
"""
import plistlib, struct, subprocess, sys, tempfile
from pathlib import Path

APP = Path("/Applications/FX Steam Launcher.app")
VERSION, OLD, NEW = "1.12.1", 30, 300
ENTITLEMENTS = {"com.apple.security.cs.allow-unsigned-executable-memory": True,
                "com.apple.security.cs.disable-library-validation": True}


def deadline(seconds):  # movabsq $ns, %rcx ; addq %rax, %rcx
    return b"\x48\xb9" + struct.pack("<Q", seconds * 10**9) + b"\x48\x01\xc1"


def main():
    if len(sys.argv) != 2 or sys.argv[1].startswith("-"):
        sys.exit(__doc__)
    version = plistlib.loads((APP / "Contents/Info.plist").read_bytes())["CFBundleShortVersionString"]
    if version != VERSION:
        sys.exit(f"FX is version {version}; this patch was only checked on {VERSION}.")
    found = [p for p in (APP / "Contents").rglob("virgl_render_server") if p.is_file()]
    if len(found) != 1:
        sys.exit("Could not find FX's graphics helper.")
    data = found[0].read_bytes()
    # The same value as printed in the two log messages (%ecx and %r8d).
    logs = [b"\xb9" + struct.pack("<I", OLD) + b"\x31\xc0\xe8", b"\x41\xb8" + struct.pack("<I", OLD) + b"\x31\xc0\xe8"]
    if data.count(deadline(OLD)) != 1:
        sys.exit("The time limit was not found exactly once. Nothing was written.")
    at = data.find(deadline(OLD))
    out = bytearray(data.replace(deadline(OLD), deadline(NEW)))
    for old in logs:
        i = data.find(old, at, at + 0x1000)
        if i >= 0:
            out[i:i + len(old)] = old.replace(struct.pack("<I", OLD), struct.pack("<I", NEW))
    folder = Path(sys.argv[1]).expanduser()
    folder.mkdir(parents=True)  # refuses to replace an existing folder
    helper = folder / "virgl_render_server"
    helper.write_bytes(out)
    helper.chmod(0o755)
    with tempfile.NamedTemporaryFile(suffix=".plist") as f:
        f.write(plistlib.dumps(ENTITLEMENTS))
        f.flush()
        subprocess.run(["/usr/bin/codesign", "--force", "--sign", "-", "--options", "runtime",
                        "--entitlements", f.name, str(helper)], check=True)
    subprocess.run(["/usr/bin/codesign", "--verify", "--strict", str(helper)], check=True)
    print(f"Made {helper} (time limit {OLD} s -> {NEW} s)")


if __name__ == "__main__":
    main()
