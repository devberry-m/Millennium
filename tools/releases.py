"""The three releases of the ROM, from recomp/releases.inc.

As a program it writes the file that tells a build which of them its code was made from."""
import argparse
import bisect
import re
from pathlib import Path
from typing import NamedTuple

SOURCE = Path(__file__).resolve().parent.parent / "recomp/releases.inc"
NUMBER_AT = 0x7FDB  # in the image: the release number of the ROM header


class Release(NamedTuple):
    number: int
    name: str
    code: str
    crc32: int
    sha1: str
    sha256: str


def _read():
    text = SOURCE.read_text(encoding="utf-8").split("*/", 1)[1]
    found = [Release(int(n), name, code, int(crc, 16), sha1, sha256) for n, name, code, crc, sha1, sha256 in re.findall(
        r'MIL_RELEASE\((\d), "([^"]+)", "([^"]+)", "([0-9a-f]{8})", "([0-9a-f]{40})",\s+"([0-9a-f]{64})"\)', text)]
    moves = [(int(at, 16), 0, int(one), int(two))
             for at, one, two in re.findall(r"MIL_MOVED\((0x[0-9A-F]{6}), (-?\d+), (-?\d+)\)", text)]
    parted = {int(message, 16): int(parts) for message, parts in re.findall(r"MIL_PARTED\((0x[0-9A-F]+), (\d+)\)", text)}
    return found, moves, parted


RELEASES, MOVES, PARTED = _read()  # MOVES: (from, by in the first release, in Rev 1, in Rev 2). PARTED: message -> parts
_STARTS = [move[0] for move in MOVES]


def release_of(image):
    """The release that an image without copier header says it is, or None. Only the digest proves it."""
    number = image[NUMBER_AT] if len(image) > NUMBER_AT else len(RELEASES)
    return RELEASES[number] if number < len(RELEASES) else None


def moved(first, number):
    """Where a release has what the first one has at this address."""
    i = bisect.bisect_right(_STARTS, first) - 1
    return first + MOVES[i][1 + number] if i >= 0 and _STARTS[i] >> 16 == first >> 16 else first


def write_built_from(folder, release):
    """`release` is None for a build without compiled code, which runs all of them."""
    number = -1 if release is None else release.number
    path = Path(folder) / "built_from_v2.c"
    text = ("/* The release of the ROM that this code was made from, see src/rom/accept.c. */\n"
            f"extern const int g_mil_built_from;\nconst int g_mil_built_from = {number};\n")
    if not path.exists() or path.read_text(encoding="utf-8") != text:
        path.write_text(text, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--rom", type=Path, required=True)
    parser.add_argument("--gen-dir", type=Path, required=True)
    args = parser.parse_args()
    data = args.rom.read_bytes()
    release = release_of(data[512:] if len(data) % 1024 == 512 else data)
    if release is None:
        parser.error(f"{args.rom} is none of the supported releases")
    write_built_from(args.gen_dir, release)
    print(f"made from {release.name} ({release.code})")


if __name__ == "__main__":
    main()
