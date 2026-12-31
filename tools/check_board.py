#!/usr/bin/env python3
"""Regression check for the winmine playfield on the *real* kernel path.

Reads the framebuffer dumped by tools/run_kernel.py (build/kernel_screen.ppm,
a binary PPM written without any third-party module) and asserts the
Minesweeper grid is actually painted.

Background: winmine builds its playfield out of 16 sprite sheets, one memory
DC + bitmap each.  When an app's windows were torn down its GDI objects were
never released, so a second launch found the 16-slot DC pool exhausted:
CreateCompatibleDC returned 0, every Select/BitBlt went nowhere and the window
showed its header (SetDIBitsToDevice draws straight to the screen) over an
empty client area.  A correctly painted board is mostly the classic #C0C0C0
button face colour; a blank one is mostly the dark window background.
"""
import sys


def read_ppm(path):
    """Return (width, height, rgb_bytes) for a binary P6 PPM."""
    with open(path, 'rb') as f:
        data = f.read()
    # Header: "P6" <ws> width <ws> height <ws> maxval, then a single whitespace.
    fields, i = [], 0
    while len(fields) < 4:
        while data[i:i + 1].isspace():
            i += 1
        if data[i:i + 1] == b'#':
            while data[i:i + 1] != b'\n':
                i += 1
            continue
        j = i
        while not data[j:j + 1].isspace():
            j += 1
        fields.append(data[i:j])
        i = j
    if fields[0] != b'P6':
        raise ValueError('not a binary PPM: %r' % fields[0])
    w, h = int(fields[1]), int(fields[2])
    i += 1                                   # single whitespace after maxval
    return w, h, data[i:i + w * h * 3]


def main(path):
    w, h, rgb = read_ppm(path)
    n = w * h
    grey = 0                                 # 0xC0C0C0 raised-cell face
    for o in range(0, n * 3, 3):
        if rgb[o] == 0xC0 and rgb[o + 1] == 0xC0 and rgb[o + 2] == 0xC0:
            grey += 1
    print('%s: %d px of button face (%.2f%% of screen)'
          % (path, grey, 100.0 * grey / n))
    # An empty client area leaves only the handful of raised borders (~183 px
    # in the 1024x768 layout); a painted 9x9 board is ~12000.
    if grey < 3000:
        print('FAIL: winmine playfield is not painted')
        return 1
    print('PASS: winmine playfield painted')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else 'build/kernel_screen.ppm'))
