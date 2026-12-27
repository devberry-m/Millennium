#!/usr/bin/env python3
"""Check translations/en against the game's script.

    python3 tools/check_translation.py [FILE ...]

Reports pieces without English, keys the game does not have, English that does not fit the box, and names, items or
numbers the English lost. Of descriptions.txt it reports the keys, the length and what has none. With files, only what is in them is checked, and nothing is said to be missing. The layout
is the one src/ui/text.c uses. Reads the ROM in ~/.cache/millennium.
"""
from __future__ import annotations

import re
import sys
from collections import Counter
from pathlib import Path

sys.dont_write_bytecode = True
from extract_script import CACHE
from script_text import Script, names, pieces

ROOT = Path(__file__).resolve().parent.parent
ENGLISH = ROOT / "translations" / "en"
LETTERING = ROOT / "src/ui/menufont.c"
WIDTH, LINES, NAME = 188, 4, 74  # pixels, lines, and pixels of a name in a narrow column
SENTENCE = 127  # bytes of a description: src/game/describe.c
SAMPLES = {  # wide examples of what the game may insert
    "hero": "Takahiro", "heroine": "Hiroko", "beth": "Takahiro", "gimmel": "Takahiro", "daleth": "Takahiro",
    "zayin": "Takahiro", "leader": "Takahiro", "who": "Hinokagutsuchi", "demon": "Hinokagutsuchi",
    "demon2": "Hinokagutsuchi", "item": "Masakado's Armor", "skill": "Mediarahan", "race": "Divine Beast",
    "race2": "Divine Beast", "number": "10000", "number2": "12", "coins": "10000", "terminal": "Kongou Shinkai",
    "stat": "Strength", "about": "",
}


class Lettering:
    """Widths of the menus' lettering: src/ui/menufont.c, and the ROM's own capitals."""

    def __init__(self, rom: bytes):
        source = LETTERING.read_text()
        drawn = source.split("kNarrow", 1)[0]
        self.width_of = {" ": 3}
        for letter, lines in re.findall(r"\{'\\?(.)', \{(.*?)\}\}", drawn):
            self.width_of[letter] = max(map(len, re.findall(r'"([.#]*)"', lines)))
        tiles = {chr(ord("0") + i): 0x01 + i for i in range(10)} | {chr(ord("A") + i): 0x0B + i for i in range(26)}
        tiles |= {c: int(t, 16) for c, t in re.findall(r"\{'\\?(.)', 0x(..)\}", source)}
        font = unpack(rom, 0x2CC815)
        for letter, tile in tiles.items():
            columns = 0
            for y in range(8):
                columns |= font[tile * 16 + 2 * y + 1]
            self.width_of[letter] = len(f"{columns:b}".strip("0"))

    def width(self, text: str, gap: int = 2) -> int:
        return sum(self.width_of.get(c, 0) + gap for c in text) - gap

    def lines(self, text: str) -> int:
        count = 0
        for part in re.sub(r"\{(\w+)\}", lambda m: SAMPLES.get(m[1], m[0]), text).split("|"):
            line = ""
            for word in part.split(" "):
                longer = f"{line} {word}" if line else word
                if line and self.width(longer) > WIDTH:
                    count, line = count + 1, word
                else:
                    line = longer
            count += 1
        return count


def unpack(rom: bytes, address: int) -> bytes:
    """The game's graphics packing ($04:8281)."""
    at, out = Script.offset(address), bytearray()
    while not (rom[at] == 0x7F and rom[at + 1] == 0xFF):
        code = rom[at]
        low = code & 31
        if code < 0x80:
            back = 0x400 - ((code & 3) << 8 | rom[at + 1])
            for _ in range((code >> 2) + 2):
                out.append(out[-back] if back <= len(out) else 0)
            at += 2
        elif code < 0xC0:
            for b in rom[at + 1:at + low + 2]:
                out += bytes((0, b)) if code >= 0xA0 else bytes((b,))
            at += low + 2
        elif code < 0xE0:
            out += rom[at + 1:at + 2] * (low + 2)
            at += 2
        else:
            out += bytes(rom[at + 1] + 32 if code == 0xFF else low + 1)
            at += 2 if code == 0xFF else 1
    return bytes(out)


def load(files) -> dict[str, str]:
    out: dict[str, str] = {}
    for path in files:
        for number, line in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
            if not line or line[0] == "#":
                continue
            key, _, english = line.partition(" ")
            if key in out:
                print(f"{Path(path).name}:{number}: {key} is there twice")
            out[key] = english
    return out


def descriptions(known: dict[str, str]) -> list[tuple[str, str]]:
    """What is wrong with descriptions.txt. What a mended spell or item does is under fixed. and its key."""
    lines, out = load([ENGLISH / "descriptions.txt"]), []
    for key, text in lines.items():
        of = key.removeprefix("fixed.")
        if of not in known or of not in lines:
            out.append(("no such key", key))
        if not text.isascii() or not text.endswith(".") or len(text) > SENTENCE:
            out.append(("no short sentence", f"{key} {text}"))
    out += [("not described", k) for k in known if re.match(r"skill\.|item\.[0-9A-E]?[0-9A-F]$|item\.F[0-9A-E]$", k)
            and k not in lines and known[k].strip()]
    return out


def main() -> int:
    rom = (CACHE / "stock-j10.sfc").read_bytes()
    script, font = Script(rom), Lettering(rom)
    english = load(sys.argv[1:] or sorted(p for p in ENGLISH.glob("*.txt") if p.name not in ("journal.txt", "descriptions.txt")))
    japanese = dict(names(script))
    for message in script.messages():
        for n, (_, text) in enumerate(pieces(message)):
            japanese[f"{message.key}.{n}"] = text
    found = Counter()

    def report(kind: str, line: str) -> None:
        found[kind] += 1
        print(f"{kind}: {line}")

    for key, text in english.items():
        if key not in japanese:
            report("no such key", key)
            continue
        if re.search(r"[^\x20-\x7E]", text):
            report("not a plain letter", f"{key} {text}")
        if not text.strip():
            report("empty", key)
        if re.match(r"[0-9A-F]{4}\.\d+$", key):
            wants, has = (sorted(set(re.findall(r"\{\w+\}", t))) for t in (japanese[key], text))
            if wants != has:
                report("inserts differ", f"{key} wants {' '.join(wants) or 'none'}: {text}")
            lines = font.lines(text)
            if lines > LINES:
                report("too long", f"{key} takes {lines} lines: {text}")
        elif key.split(".")[0] in ("demon", "item", "skill", "race", "terminal"):
            brief = text.split("|")[-1]
            if font.width(brief, 1) > NAME:
                report("name too wide", f"{key} {brief} ({font.width(brief, 1)})")
    if not sys.argv[1:]:
        for kind, line in descriptions(japanese):
            report(kind, line)
        missing = [k for k in japanese if k not in english]
        by_table = Counter(k[0] if re.match(r"[0-9A-F]{4}\.", k) else k.split(".")[0] for k in missing)
        if missing:
            print("without English:", ", ".join(f"{t}: {n}" for t, n in sorted(by_table.items())))
    print(f"{len(english)} lines checked,", ", ".join(f"{n} {k}" for k, n in found.items()) or "nothing to report")
    return bool(found)


if __name__ == "__main__":
    sys.exit(main())
