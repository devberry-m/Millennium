#!/usr/bin/env python3
"""Writes the Japanese text of your ROM beside the keys of translations/en.

    python3 tools/extract_script.py [ROM] [FOLDER]

It goes to ~/.cache/millennium/script. That text is the game's: do not add it to the repository.
"""
from __future__ import annotations

import sys
from pathlib import Path

from script_text import Script, names, pieces
from verify_rom import cached_rom

CACHE = Path.home() / ".cache" / "millennium"


def main() -> int:
    rom = Path(sys.argv[1]) if len(sys.argv) > 1 else cached_rom()
    folder = Path(sys.argv[2]) if len(sys.argv) > 2 else CACHE / "script"
    script = Script(rom.read_bytes())
    folder.mkdir(parents=True, exist_ok=True)
    found = list(names(script))
    (folder / "names.txt").write_text("".join(f"{k} {t}\n" for k, t in found), encoding="utf-8")
    total = 0
    for table, (_, count) in enumerate(script.tables):
        lines = []
        for i in range(count):
            message = script.message(table << 12 | i)
            lines += [f"{message.key}.{n} {t}\n" for n, (_, t) in enumerate(pieces(message))]
        (folder / f"table{table}.txt").write_text("".join(lines), encoding="utf-8")
        total += len(lines)
        print(f"table{table}: {count} messages, {len(lines)} pieces")
    print(f"{len(found)} names, {total} pieces, in {folder}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
