#!/usr/bin/env python3
"""Count how much of the game's script a fan translation's patch has English for.

    python3 tools/check_patch.py PATCH [--on-top PATCH2] [ROM]

PATCH is Aeon Genesis's smt2e.ips or the zip it came in, PATCH2 A Friendly Irin's smt2e_QoL.ips, and ROM your own, by
default the one in ~/.cache/millennium. It prints numbers only, none of the text. It runs the same code as the game, so it needs a C compiler and the framework.
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from verify_rom import cached_rom  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
RUNNER = ROOT / "snesrecomp" / "runner" / "src"
SOURCES = ["tests/patch_script.c", "src/rom/release.c", "src/script/file.c", "src/script/message.c", "src/script/pages.c",
           "src/script/patch_file.c", "src/script/patch_text.c", "src/ui/menufont.c", "src/gfx/unpack.c"]
FRAMEWORK = ["rom_patch.c", "sha256.c", "crc32.c"]
MOD_CORE = ROOT / "snesrecomp" / "external" / "shared-cores" / "recomp-mod-core"


def build(folder: Path, *options: str) -> Path | None:
    """The program in tests/patch_script.c, or None if it cannot be built here."""
    compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
    if not compiler or not (RUNNER / "rom_patch.c").exists():
        return None
    out = folder / "patch_script"
    includes = [ROOT / "src", ROOT / "recomp", RUNNER, RUNNER / "snes", MOD_CORE / "include", ROOT / "snesrecomp" / "third_party",
                ROOT / "recomp-ui" / "src" / "third_party"]
    subprocess.run([compiler, "-std=gnu11", "-O1", *options, *(f"-I{i}" for i in includes),
                    *(str(ROOT / s) for s in SOURCES), *(str(RUNNER / s) for s in FRAMEWORK),
                    str(MOD_CORE / "src" / "rmod_sha256.c"), "-o", str(out), "-lm"],
                   check=True)
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("patch")
    parser.add_argument("--on-top", metavar="PATCH2")
    parser.add_argument("rom", nargs="?", default=cached_rom())
    options = parser.parse_args()
    second = [options.on_top] if options.on_top else []
    with tempfile.TemporaryDirectory() as folder:
        program = build(Path(folder))
        if not program:
            print("This needs a C compiler and the framework in snesrecomp/.")
            return 2
        return subprocess.run([str(program), "count", str(options.rom), options.patch, *second]).returncode


if __name__ == "__main__":
    sys.exit(main())
