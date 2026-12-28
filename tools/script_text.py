"""Reads the game's text out of a stock ROM.

Used by extract_script.py and check_translation.py. Nothing read here may be
committed: the repository holds only keys and English.

Messages are Huffman coded, four bits a step, and number `table << 12 | index`
finds one ($03:B07E). A code below $4000 is a character of the font at $0F:955F,
with $2000 for a dakuten and $1000 for a handakuten; $4000 and up are commands,
which take what they need from the event script and not from the text.
Names of items, demons and so on are plain bytes that end with $FF.
"""
from __future__ import annotations

from dataclasses import dataclass
from functools import cached_property
from pathlib import Path
import unicodedata

from releases import PARTED, moved, release_of

SPACE = 0
_ASCII_FONT = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"
_FONT_CACHE = Path.home() / ".cache" / "millennium" / "font.txt"
FONT = _FONT_CACHE.read_text(encoding="utf-8").strip("\r\n") if _FONT_CACHE.is_file() else _ASCII_FONT

TABLES = 7
TABLE_LIST = 0x03B13B
TREES = {0: 0x20EB19, 1: 0x28F808}     # everything else, and talking to demons ($0523)
TALK = {4, 5}                          # the message tables that use the second
ENDS = {0: {0x00}, 1: {0x00, 0x0F, 0x14, 0x61}}
NEXT_BYTE = 0x0E                       # in talks: the text goes on at the next whole byte


def char(code: int) -> str:
    at = code & 0x3FF
    c = FONT[at] if at < len(FONT) else f"[{at:03X}]"
    if code & 0x2000:
        c = unicodedata.normalize("NFC", c + chr(0x3099))
    elif code & 0x1000:
        c = unicodedata.normalize("NFC", c + chr(0x309A))
    return c


@dataclass
class Message:
    number: int
    address: int
    codes: list[int]

    @property
    def key(self) -> str:
        return f"{self.number:04X}"

    def text(self, commands: dict[int, str] | None = None) -> str:
        names = commands or {}
        return "".join(char(c) if c < 0x4000 else names.get(c & 0x3FF, f"<{c & 0x3FF:02X}>") for c in self.codes)


class Script:
    """The script of any release of the ROM. Messages have the numbers of the first release, and `place` takes its addresses."""

    def __init__(self, rom: bytes):
        release = release_of(rom)
        self.rom = rom
        self.release = release.number if release else 0

    def place(self, first: int) -> int:
        return moved(first, self.release)

    @staticmethod
    def offset(address: int) -> int:
        return (address >> 16 & 0x3F) * 0x8000 + (address & 0x7FFF)

    def byte(self, address: int) -> int:
        return self.rom[self.offset(address)]

    def word(self, address: int) -> int:
        at = self.offset(address)
        return self.rom[at] | self.rom[at + 1] << 8

    def long(self, address: int) -> int:
        return self.word(address) | self.byte(address + 2) << 16

    def pointer(self, address: int) -> int:
        """The bank comes first in these."""
        return self.byte(address) << 16 | self.word(address + 1)

    @property
    def _more(self) -> list[tuple[int, int]]:
        """(message, how many more there are for it than in the first release)"""
        return [(number, parts - 1) for number, parts in PARTED.items()] if self.release else []

    @cached_property
    def tables(self) -> list[tuple[int, int]]:
        """(address, messages) of each message table; it ends where its first message starts."""
        out = []
        for i in range(TABLES):
            top = self.long(self.place(TABLE_LIST) + 3 * i)
            count, end = 0, 0x7FFFFFFF
            while top + 3 * count < end and top + 3 * count & 0xFFFF < 0xFFFE and top + 3 * count & 0x8000:
                to = self.pointer(top + 3 * count)
                if not (0x208000 <= to < 0x400000 and to & 0x8000):
                    break
                if to >> 16 == top >> 16 and to > top:
                    end = min(end, to)
                count += 1
            out.append((top, count - sum(more for number, more in self._more if number >> 12 == i)))
        return out

    def decode(self, address: int, talk: bool = False, limit: int = 4000) -> list[int]:
        tree, at, high, out = TREES[talk], address, True, []
        while len(out) < limit:
            node = 0
            while True:
                b = self.byte(at)
                step = b >> 4 if high else b & 15
                if not high:
                    at += 1
                high = not high
                node = self.word(tree + node + 2 * step)
                if node == 0x7FFF:
                    node = 0x8000
                if node & 0x8000:
                    break
            code = node & 0x7FFF
            out.append(code)
            if code & 0x4000 and code & 0x3FF in ENDS[talk]:
                break
            if talk and code & 0x4000 and code & 0x3FF == NEXT_BYTE and not high:
                at, high = at + 1, True
        return out

    def message(self, number: int) -> Message:
        top, _ = self.tables[number >> 12]
        here = (number & 0xFFF) + sum(more for n, more in self._more if n >> 12 == number >> 12 and n < number)
        codes: list[int] = []
        for part in range(1 + dict(self._more).get(number, 0)):
            # Each part has an end of its own.
            codes = codes[:-1] + self.decode(self.pointer(top + 3 * (here + part)), number >> 12 in TALK)
        return Message(number, self.pointer(top + 3 * here), codes)

    def messages(self):
        for table, (_, count) in enumerate(self.tables):
            for i in range(count):
                yield self.message(table << 12 | i)


# ---- Names: plain bytes that end with $FF ----

_DAKUTEN, _HANDAKUTEN, _VU = 0x03B826, 0x03B84E, 0xCD
# name of the table, its list of 16-bit pointers and how many there are
NAME_TABLES = {
    "item": (0x00ED71, 300), "skill": (0x00E85B, 160), "demon": (0x04B842, 311), "race": (0x04B6E4, 43),
    "terminal": (0x00F8D8, 16), "choice": (0x00E341, 132),
}
# Runs of strings that are found one by one: first and last address.
STRING_RUNS = ((0x00F96C, 0x00F9B7), (0x00F9E5, 0x00FB14), (0x03AF98, 0x03AFE8), (0x03E56D, 0x03E800),
               (0x2AD1C9, 0x2AD800))
# Between them are a few bytes of something else.
NO_NAMES = {0x00FAC3, 0x03AF98, 0x2AD635}


def byte_text(script: Script, address: int, limit: int = 40) -> str:
    out = ""
    for i in range(limit):
        b = script.byte(address + i)
        if b == 0xFF:
            break
        if b == _VU:
            out += unicodedata.normalize("NFC", chr(0x30A6) + chr(0x3099)) if len(FONT) > len(_ASCII_FONT) else "[0CD]"
        elif b >= 0xC3:
            if b - 0xC3 >= 10:
                return ""
            out += char(script.byte(script.place(_HANDAKUTEN) + b - 0xC3) | 0x1000)
        elif b >= 0x9B:
            out += char(script.byte(script.place(_DAKUTEN) + b - 0x9B) | 0x2000)
        else:
            out += FONT[b] if b < len(FONT) else f"[{b:03X}]"
    return out.strip()


def names(script: Script):
    """(key, Japanese) of every name: `table.index`, or `text.address` for the others."""
    for table, (top, count) in NAME_TABLES.items():
        for i in range(count):
            text = byte_text(script, top & 0xFF0000 | script.word(script.place(top) + 2 * i))
            if text:
                yield f"{table}.{i:02X}", text
    for first, last in STRING_RUNS:
        at = first
        while at < last:
            text = byte_text(script, script.place(at)) if at not in NO_NAMES else ""
            if text:
                yield f"text.{at:06X}", text
            while script.byte(script.place(at)) != 0xFF:
                at += 1
            at += 1


# ---- Pieces: what is in the box between two waits ----

# What a command stands for in the English.
INSERTS = {
    False: {0x04: "hero", 0x05: "heroine", 0x18: "demon", 0x19: "demon2", 0x1B: "item", 0x37: "beth", 0x38: "gimmel",
            0x39: "daleth", 0x3A: "zayin", 0x57: "about", 0x67: "race", 0x68: "race2", 0x6F: "leader", 0x70: "who",
            0x71: "number", 0x76: "number2", 0x7B: "skill", 0x82: "stat", 0x84: "terminal", 0x88: "coins"},
    True: {0x62: "item", 0x63: "demon", 0x64: "race", 0x69: "number", 0x6B: "hero", 0x6E: "who", 0x6F: "demon2"},
}
NEW_LINE = {False: {0x03}, True: {0x65}}
BREAKS = {False: {0x01, 0x02}, True: {0x61, 0x66, 0x67}}    # a button is awaited, or the box is emptied


def pieces(message: Message) -> list[tuple[int, str]]:
    """(place of its first code, Japanese) of each piece with something to see. Lines are parted by |."""
    talk = message.number >> 12 in TALK
    out, first, text, any_text = [], 0, "", False
    for i, c in enumerate(message.codes + [0x4000 | 0x01 if not talk else 0x4000 | 0x67]):
        low = c & 0x3FF
        if not c & 0x4000:
            text += char(c)
            any_text |= low != SPACE
        elif low in INSERTS[talk]:
            text += "{" + INSERTS[talk][low] + "}"
            any_text = True
        elif low in NEW_LINE[talk]:
            text += "|"
        elif low in BREAKS[talk]:
            if any_text:
                out.append((first, "|".join(line.strip() for line in text.split("|")).strip("|")))
            first, text, any_text = i + 1, "", False
    return out
