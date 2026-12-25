#!/usr/bin/env python3
# python3 tools/gen_logo.py [tools/logo.png] -> logo.h
# The title logo from a 128 x 32 black and white PNG (white = lit), packed small: the image is cut into runs of equal
# rows; per run of rows: a byte y << 2 | rows (1-3), a byte x of the first lit pixel, then one byte per lit stretch:
# gap << 4 | width (gap: unlit pixels before it, width 1-15; a longer stretch or gap is split: a width 0 is a gap
# only, a gap 0 goes on with the stretch before), and a 0 to end the run. A header 0 ends the logo.
# The game draws every stretch with dot(x, y, width, rows) (title.h). Checked: unpacking gives the PNG back exactly.
# A PNG with transparency (as tools/logo.png): white = the logo, opaque black = its black edge, transparent = the
# demo shows through. The edge is not stored: the game draws, before the white, a black box one pixel bigger than
# every stretch, reaching back to the stretch before it in the run when the gap is at most LOGO_GAP pixels; the few
# edge pixels that rule misses become black rect() calls (LOGO_FIX). Checked like the white.
import sys, os
from PIL import Image
here = os.path.dirname(os.path.abspath(__file__))
src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, 'logo.png')
im = Image.open(src).convert('RGBA')
W, H = im.size
assert W == 128 and H <= 32, (W, H)
rows = [''.join('#' if im.getpixel((x, y))[3] > 127 and im.getpixel((x, y))[0] > 127 else '.' for x in range(W)) for y in range(H)]
transparent = any(im.getpixel((x, y))[3] <= 127 for y in range(H) for x in range(W))
MASK = [[im.getpixel((x, y))[3] > 127 for x in range(W)] for y in range(H)]
GAP = 12
data = []
y = 0
while y < H:
    n = 1
    while n < 3 and y + n < H and rows[y + n] == rows[y]: n += 1
    r = rows[y]
    if '#' in r:
        assert y > 0, 'row 0 must stay empty (a header 0 ends the logo)'
        x0 = r.index('#'); s = r[x0:].rstrip('.')
        data += [y << 2 | n, x0]
        i, gap = 0, 0
        while i < len(s):
            j = i
            while j < len(s) and s[j] == '#': j += 1
            w = j - i
            while gap > 15: data.append(15 << 4); gap -= 15
            while w > 15: data.append(gap << 4 | 15); gap = 0; w -= 15
            data.append(gap << 4 | w)
            k = j
            while k < len(s) and s[k] == '.': k += 1
            gap, i = k - j, k
        data.append(0)
    y += n
data.append(0)
# unpack, as the game does, and compare
img = [[0] * W for _ in range(H)]
p = 0
while data[p]:
    y0, n, x = data[p] >> 2, data[p] & 3, data[p + 1]; p += 2
    while data[p]:
        x += data[p] >> 4
        for k in range(data[p] & 15):
            for yy in range(y0, y0 + n): img[yy][x] = 1
            x += 1
        p += 1
    p += 1
assert all(img[yy][xx] == (rows[yy][xx] == '#') for yy in range(H) for xx in range(W)), 'unpack differs'
fix = []
if transparent:                                   # the black edge, as the game draws it
    E = [[False] * W for _ in range(H)]
    p = 0
    while data[p]:
        y0, n, x = data[p] >> 2, data[p] & 3, data[p + 1]; p += 2; e = 0
        while data[p]:
            x += data[p] >> 4; w = data[p] & 15
            if w:
                a = e if e and x - e <= GAP else x - 1
                for yy in range(y0 - 1, y0 + n + 1):
                    for xx in range(a, x + w + 1):
                        if 0 <= yy < H and 0 <= xx < W: E[yy][xx] = True
                e = x + w
            x += w; p += 1
        p += 1
    assert not any(E[yy][xx] and not MASK[yy][xx] for yy in range(H) for xx in range(W)), 'the rule paints outside the edge'
    miss = [[MASK[yy][xx] and not E[yy][xx] and rows[yy][xx] != '#' for xx in range(W)] for yy in range(H)]
    for yy in range(H):                           # the missed pixels as rectangles (greedy: widest run, then down)
        for xx in range(W):
            if miss[yy][xx]:
                w = 1
                while xx + w < W and miss[yy][xx + w]: w += 1
                h = 1
                while yy + h < H and all(miss[yy + h][xx + k] for k in range(w)): h += 1
                for a in range(h):
                    for b in range(w): miss[yy + a][xx + b] = False
                fix.append((xx, yy, w, h))
    for (fx, fy, fw, fh) in fix:
        for yy in range(fy, fy + fh):
            for xx in range(fx, fx + fw): E[yy][xx] = True
    assert all((E[yy][xx] or rows[yy][xx] == '#') == MASK[yy][xx] for yy in range(H) for xx in range(W)), 'edge differs'
out = ['// made by tools/gen_logo.py from tools/logo.png - do not edit', '#ifndef LOGO_H', '#define LOGO_H',
       f'static const uint8_t PROGMEM logoRle[{len(data)}] = {{']
for k in range(0, len(data), 16): out.append('  ' + ', '.join(f'0x{v:02x}' for v in data[k:k + 16]) + ',')
out += ['};']
if transparent:
    out += [f'#define LOGO_GAP {GAP}                     // the black edge fills gaps up to this many pixels in a run',
            '#define LOGO_FIX() { ' + ' '.join(f'rect({a}, {b}, {c}, {d}, 0);' for a, b, c, d in fix) + ' }   // the edge pixels the rule misses']
out += ['#endif', '']
open(os.path.join(here, '..', 'logo.h'), 'w').write('\n'.join(out))
print(f'logo.h: {len(data)} + {4 * len(fix)} bytes (checked: unpacks to the PNG)', 'edge fixes', fix)
