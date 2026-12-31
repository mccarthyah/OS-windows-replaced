#!/usr/bin/env python3
"""Regression check for the winmine playfield on the *real* kernel path.

Reads the framebuffer dumped by tools/run_kernel.py (build/kernel_screen.ppm)
and asserts the Minesweeper grid is actually painted.

Background: winmine builds its playfield out of 16 sprite sheets, one memory
DC + bitmap each.  When an app's windows were torn down its GDI objects were
never released, so a second launch found the 16-slot DC pool exhausted:
CreateCompatibleDC returned 0, every Select/BitBlt went nowhere and the window
showed its header (SetDIBitsToDevice draws straight to the screen) over an
empty client area.  A correctly painted board is mostly the classic #C0C0C0
button face colour; a blank one is mostly the dark window background.
"""
import sys
from PIL import Image


def main(path):
    im = Image.open(path).convert('RGB')
    px = im.get_flattened_data() if hasattr(im, 'get_flattened_data') else im.getdata()
    grey = sum(1 for p in px if p == (192, 192, 192))   # 0xC0C0C0 raised-cell face
    total = im.size[0] * im.size[1]
    print('%s: %d px of button face (%.2f%% of screen)' % (path, grey, 100.0 * grey / total))
    # An empty client area leaves only the handful of raised borders (~183 px
    # in the 1024x768 layout); a painted 9x9 board is ~12000.
    if grey < 3000:
        print('FAIL: winmine playfield is not painted')
        return 1
    print('PASS: winmine playfield painted')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else 'build/kernel_screen.ppm'))
