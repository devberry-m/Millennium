#!/usr/bin/env python3
"""make_icons.py: all icons of the program, from the one small picture below.

Writes assets/icons (Windows, macOS, Linux), the picture for the launcher, Android's drawables and the pixels that
src/ui/window_icon.c gives to the window. Run it again after a change here."""
import io
import struct
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
ICONS = ROOT / 'assets/icons'
LAUNCHER = ROOT / 'launcher_assets/img'
ANDROID = ROOT / 'android/res'
NAME = 'millennium'
CELLS = 16

COLORS = {
    'N': '#0A0A16', 'n': '#1B0E1A', 'r': '#4E1218', 'R': '#A3221A', 'O': '#E2581E',  # the sky, from night to fire
    'H': '#3A1712', 'M': '#66702E', 'm': '#3C431D', 'q': '#23260F',  # the ruins around the city
    'A': '#F4F4FA', 'B': '#D3D6E4', 'C': '#AEB3C8', 'D': '#8A8FA8', 'E': '#696E88', 'F': '#4F536B',  # the pyramid
    'W': '#F3EFE6', 'w': '#B7B4C0', 'S': '#5F637A', 'k': '#1D1A26', 'G': '#F2AE3A',  # the blocks on their pillars
}
FAR = 'NnrROHMmq'  # what lies behind the city, a layer of its own on Android
# TOKYO Millennium, up to all four edges.
SCENE = (
    'NNNNNNNNNNNNNNNN',
    'NNNNNNNNNNNNNNNN',
    'nnnnnnnCFnnnnnnn',
    'nnnnnnCCFFnnnnnn',
    'rrrrrBCCEFFrrrrr',
    'rrrrBBBCEEFFrrrr',
    'RRRBBBBBDEEEFRRR',
    'ROABBBBBDDEEEEOR',
    'OAAAABBBDDDDEEEO',
    'HWWWWkGGGGkWWWWH',
    'MwwwwkCDDEkwwwwM',
    'MMSkSkCDDEkSkSMM',
    'mMMkSkSkkSkSkMMm',
    'qmMMkkSkkSkkMMmq',
    'qqmMMMkkkkMMMmqq',
    'qqqmmMMMMMMmmqqq',
)
# In one color, for Android's themed icons.
PLAIN = (
    '................',
    '................',
    '................',
    '.......##.......',
    '......####......',
    '.....######.....',
    '....########....',
    '...##########...',
    '................',
    '...###.##.###...',
    '...###.##.###...',
    '....#..##..#....',
    '................',
    '................',
    '................',
    '................',
)


def rgba(color):
    return tuple(int(color[i:i + 2], 16) for i in (1, 3, 5)) + (255,)


def runs(grid):
    """Cells of one color side by side, as (x, y, width, letter): fewer shapes, and no seams between them."""
    for y, row in enumerate(grid):
        x = 0
        while x < len(row):
            end = x
            while end < len(row) and row[end] == row[x]:
                end += 1
            if row[x] != '.':
                yield x, y, end - x, row[x]
            x = end


def badge(size):
    """The scene with round corners. A cell is always a whole number of pixels."""
    fine, cell = size * 4, size // CELLS
    mask = Image.new('L', (fine, fine), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, fine - 1, fine - 1), round(fine * .22), fill=255)
    out = Image.new('RGBA', (size, size))
    draw = ImageDraw.Draw(out)
    for x, y, width, letter in runs(SCENE):
        draw.rectangle((x * cell, y * cell, (x + width) * cell - 1, (y + 1) * cell - 1), fill=rgba(COLORS[letter]))
    out.putalpha(mask.resize((size, size), Image.Resampling.LANCZOS))
    return out


def write_svg(path):
    shapes = [f'    <rect x="{x}" y="{y}" width="{w}" height="1" fill="{COLORS[c]}"/>' for x, y, w, c in runs(SCENE)]
    path.write_text('\n'.join([
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16">',
        '  <clipPath id="round"><rect width="16" height="16" rx="3.5"/></clipPath>',
        '  <g clip-path="url(#round)" shape-rendering="crispEdges">', *shapes, '  </g>', '</svg>', '']), 'utf-8')


def layers():
    """The far layer, with what the city hides filled in from the side, and the city by itself."""
    far, near = [], []
    for row in SCENE:
        line = ''
        for letter in row:
            line += letter if letter in FAR else line[-1]
        far.append(line)
        near.append(''.join('.' if letter in FAR else letter for letter in row))
    return far, near


def write_drawable(grid, path, edges=False):
    """In the middle 64 of the 108 units of an adaptive icon, of which 72 show at most. With edges, the outermost cells
    go on to the rim."""
    parts = {}
    ends = lambda first, cells: (0 if edges and first == 0 else 22 + first * 4,
                                 108 if edges and first + cells == CELLS else 22 + (first + cells) * 4)
    for x, y, w, c in runs(grid):
        (left, right), (top, bottom) = ends(x, w), ends(y, 1)
        parts.setdefault(COLORS.get(c, '#FFFFFF'), []).append(f'M{left},{top}h{right - left}v{bottom - top}h-{right - left}z')
    path.write_text('\n'.join([
        '<?xml version="1.0" encoding="utf-8"?>',
        '<vector xmlns:android="http://schemas.android.com/apk/res/android"',
        '    android:width="108dp" android:height="108dp"',
        '    android:viewportWidth="108" android:viewportHeight="108">',
        *(f'    <path android:fillColor="{color}" android:pathData="{"".join(p)}" />' for color, p in parts.items()),
        '</vector>', '']), 'utf-8')


def write_pixels(path):
    """For the window: 0xRRGGBB for each cell."""
    path.write_text('\n'.join([
        '/* Written by tools/make_icons.py. */', f'enum {{ kCells = {CELLS} }};',
        'static const uint32_t kScene[kCells][kCells] = {',
        *('  {' + ', '.join('0x' + COLORS[c][1:] for c in row) + '},' for row in SCENE), '};', '']), 'utf-8')


def write_ico_exact(frames: list[Image.Image], path: Path):
    """Write a standard Windows .ico preserving exact pixel frames (32-bit DIB for <256px, PNG for 256px)."""
    entries, blobs = [], []
    for im in frames:
        rgba = im.convert('RGBA')
        w, h = rgba.size
        if w >= 256:
            buf = io.BytesIO()
            rgba.save(buf, format='PNG', optimize=True)
            payload = buf.getvalue()
        else:
            # Bottom-up 32-bit BGRA DIB + 1-bit padded AND mask
            bih = struct.pack('<IIIHHIIIIII', 40, w, h * 2, 1, 32, 0, w * h * 4, 0, 0, 0, 0)
            xor_rows, and_rows = [], []
            stride_and = ((w + 31) // 32) * 4
            px = rgba.load()
            for y in range(h - 1, -1, -1):
                row_bgra = bytearray()
                row_and = bytearray(stride_and)
                for x in range(w):
                    r, g, b, a = px[x, y]
                    row_bgra.extend((b, g, r, a))
                    if a == 0:
                        row_and[x >> 3] |= (0x80 >> (x & 7))
                xor_rows.append(bytes(row_bgra))
                and_rows.append(bytes(row_and))
            payload = bih + b''.join(xor_rows) + b''.join(and_rows)
        entries.append((0 if w >= 256 else w, 0 if h >= 256 else h, len(payload)))
        blobs.append(payload)

    offset = 6 + 16 * len(entries)
    out = bytearray(struct.pack('<HHH', 0, 1, len(entries)))
    for w_b, h_b, size in entries:
        out.extend(struct.pack('<BBBBHHII', w_b, h_b, 0, 0, 1, 32, size, offset))
        offset += size
    for blob in blobs:
        out.extend(blob)
    path.write_bytes(bytes(out))


def write_tga_rgba(im: Image.Image, path: Path):
    """Uncompressed 32-bit BGRA top-left-origin TGA for recomp-ui brand_game.tga & window_icon_path."""
    rgba = im.convert('RGBA')
    w, h = rgba.size
    header = bytearray(18)
    header[2] = 2            # uncompressed true-color
    header[12:14] = w.to_bytes(2, 'little')
    header[14:16] = h.to_bytes(2, 'little')
    header[16] = 32          # 32 bpp
    header[17] = 0x20 | 8    # top-left origin + 8 alpha bits
    raw = rgba.tobytes()
    bgra = bytearray(len(raw))
    bgra[0::4] = raw[2::4]
    bgra[1::4] = raw[1::4]
    bgra[2::4] = raw[0::4]
    bgra[3::4] = raw[3::4]
    path.write_bytes(bytes(header) + bytes(bgra))


def main():
    for grid in (SCENE, PLAIN):
        assert len(grid) == CELLS and all(len(row) == CELLS for row in grid)
    for folder in (ICONS, LAUNCHER, ANDROID / 'drawable'):
        folder.mkdir(parents=True, exist_ok=True)
    size = {s: badge(s) for s in (16, 32, 48, 64, 128, 256, 512, 1024)}
    write_svg(ICONS / f'{NAME}.svg')
    for s in (16, 32, 48, 256):
        size[s].save(ICONS / f'{NAME}-{s}.png', optimize=True)
    size[512].save(ICONS / f'{NAME}.png', optimize=True)
    write_ico_exact([size[s] for s in (16, 32, 48, 64, 256)], ICONS / f'{NAME}.ico')
    size[1024].save(ICONS / f'{NAME}.icns', format='ICNS', append_images=[size[s] for s in (16, 32, 64, 128, 256, 512)])
    (ICONS / f'io.github.devberry_m.{NAME}.desktop').write_text(
        '[Desktop Entry]\nType=Application\nName=Millennium\nComment=Native static-recompilation port of a 1994 RPG\n'
        f'Exec={NAME}\nIcon={NAME}\nCategories=Game;RolePlaying;\nTerminal=false\n', 'utf-8')
    write_tga_rgba(size[64], LAUNCHER / 'brand_game.tga')
    far, near = layers()
    write_drawable(far, ANDROID / f'drawable/{NAME}_icon_far.xml', edges=True)
    write_drawable(near, ANDROID / f'drawable/{NAME}_icon.xml')
    write_drawable(PLAIN, ANDROID / f'drawable/{NAME}_icon_mono.xml')
    write_pixels(ROOT / 'src/ui/window_icon_pixels.h')


if __name__ == '__main__':
    main()
