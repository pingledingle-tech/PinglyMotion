#!/usr/bin/env python3
"""The program icon (src/icons/pinglymotion.ico, made by tools/make_app_icon.py).

- It holds the sizes Windows uses (16 to 256 px), each as a PNG picture.
- The 256 px picture is the first, because the Linux builds take picture 0
  ("convert ...ico[0]" in .github/workflows/release.yml and latest.yml).
- The running program shows it on its windows: the Windows resource file names
  it IDI_ICON1 (the name Qt looks for; another name left the taskbar without
  it), and icons.qrc carries it for QApplication::setWindowIcon.
- The corners are see-through (a rounded square) and the middle of the head is
  white, so the white figure on the dark square is there.
Standard library only.
"""
import os
import struct
import sys
import unittest
import zlib

ICO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "icons", "pinglymotion.ico")


def entries(data):
    reserved, kind, count = struct.unpack_from("<HHH", data, 0)
    assert reserved == 0 and kind == 1
    out = []
    for i in range(count):
        w, h, _, _, _, _, size, offset = struct.unpack_from("<BBBBHHII", data, 6 + 16 * i)
        out.append((w or 256, h or 256, data[offset:offset + size]))
    return out


def png_rgba(blob):
    """width, height and rows of (r, g, b, a) of an 8-bit RGBA PNG."""
    assert blob[:8] == b"\x89PNG\r\n\x1a\n"
    pos, idat, width, height = 8, b"", 0, 0
    while pos < len(blob):
        length, kind = struct.unpack_from(">I4s", blob, pos)
        body = blob[pos + 8:pos + 8 + length]
        if kind == b"IHDR":
            width, height, depth, colour = struct.unpack_from(">IIBB", body)
            assert depth == 8 and colour == 6, "expected 8-bit RGBA"
        elif kind == b"IDAT":
            idat += body
        pos += 12 + length
    raw = zlib.decompress(idat)
    stride, rows, prev = width * 4, [], bytearray(width * 4)
    for y in range(height):
        f = raw[y * (stride + 1)]
        line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for x in range(stride):
            a = line[x - 4] if x >= 4 else 0
            b = prev[x]
            c = prev[x - 4] if x >= 4 else 0
            if f == 1: line[x] = (line[x] + a) & 255
            elif f == 2: line[x] = (line[x] + b) & 255
            elif f == 3: line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append([tuple(line[i:i + 4]) for i in range(0, stride, 4)])
        prev = line
    return width, height, rows


class AppIconTest(unittest.TestCase):
    def setUp(self):
        with open(ICO, "rb") as f:
            self.items = entries(f.read())

    def test_sizes_and_order(self):
        sizes = [w for w, h, _ in self.items]
        self.assertEqual(sizes[0], 256, "the 256 px picture must be first (the Linux builds take picture 0)")
        for n in (16, 24, 32, 48, 64, 128, 256):
            self.assertIn(n, sizes)
        for w, h, blob in self.items:
            self.assertEqual(w, h)
            self.assertEqual(blob[:8], b"\x89PNG\r\n\x1a\n")

    def test_white_figure_on_dark_rounded_square(self):
        w, h, rows = png_rgba(self.items[0][2])
        self.assertEqual((w, h), (256, 256))
        self.assertLess(rows[1][1][3], 30, "corner should be see-through")
        r, g, b, a = rows[w // 2][8]  # the left edge, half way down: dark
        self.assertGreater(a, 200)
        self.assertLess(max(r, g, b), 90)
        r, g, b, a = rows[int(0.19 * h)][w // 2]  # the middle of the head: white
        self.assertGreater(min(r, g, b), 230)

    def test_running_program_finds_it(self):
        src = os.path.join(os.path.dirname(ICO))
        rc = open(os.path.join(src, "..", "pinglymotion.rc"), encoding="utf-8").read()
        self.assertRegex(rc, r"(?m)^IDI_ICON1\s+ICON\s+ICON_FILENAME\s*$")
        self.assertIn('"icons\\\\pinglymotion.ico"', rc)
        qrc = open(os.path.join(src, "..", "icons.qrc"), encoding="utf-8").read()
        self.assertIn("<file>icons/pinglymotion.ico</file>", qrc)
        window = open(os.path.join(src, "..", "pinglymotionwindow.cpp"), encoding="utf-8").read()
        self.assertIn('":/icons/icons/pinglymotion.ico"', window)
        self.assertIn("QApplication::setWindowIcon(", window)


if __name__ == "__main__":
    sys.exit(0 if unittest.main(exit=False).result.wasSuccessful() else 1)
