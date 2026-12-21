#!/usr/bin/env python3
"""Generate src/gfx/font_unifont.c from the u8g2-format GNU Unifont bundled with
the vendor Arduino_GFX library (CrowPanel repo, example/Arduino/LibrariesPico3.5/
GFX_Library_for_Arduino/src/font/u8g2_font_unifont_h_utf8.h).

Font license (from the source header): SIL Open Font License 1.1 and GPLv2+
with the GNU Font Embedding Exception. Copyright (C) 1998-2021 Roman Czyborra,
Paul Hardy, Qianqian Fang, Andrew Miller, Johnnie Weaver, David Corbett,
Nils Moskopp, Rebecca Bettencourt, et al.

Only a subset of code points is exported (ASCII, Cyrillic incl. Ukrainian,
punctuation and UI symbols). Output format: fixed 16-pixel cell height,
width 8 or 16, 1 bit per pixel, MSB = leftmost pixel, rows top to bottom.

Usage:
  python3 -I tools/gen_font.py <path/to/u8g2_font_unifont_h_utf8.h> src/gfx/font_unifont.c
  python3 -I tools/gen_font.py <font.h> --show "ҐЄІЇ'"   # ASCII-art preview
"""
import hashlib
import sys

# ---------------------------------------------------------------- code points
RANGES = [
    (0x20, 0x7E),      # ASCII
    (0xA0, 0xBF),      # Latin-1 punctuation (« » ° ± · µ etc.)
    (0xD7, 0xD7),      # ×
    (0x2BC, 0x2BC),    # ʼ modifier letter apostrophe (Ukrainian orthography)
    (0x400, 0x45F),    # Cyrillic basic (Ukrainian Є І Ї, Russian, etc.)
    (0x490, 0x491),    # Ґ ґ
    (0x2013, 0x2014),  # – —
    (0x2018, 0x201E),  # ‘ ’ ‚ “ ” „
    (0x2022, 0x2022),  # •
    (0x2026, 0x2026),  # …
    (0x2116, 0x2116),  # №
    (0x2190, 0x2193),  # ← ↑ → ↓
    (0x21B5, 0x21B5),  # ↵
    (0x21E7, 0x21E7),  # ⇧
    (0x232B, 0x232B),  # ⌫
    (0x2588, 0x2588),  # █
    (0x25B2, 0x25B2),  # ▲
    (0x25BC, 0x25BC),  # ▼
    (0x25CF, 0x25CF),  # ●
    (0x2713, 0x2713),  # ✓
    (0x2717, 0x2717),  # ✗
    (0xFFFD, 0xFFFD),  # replacement character (used for missing glyphs)
]
CELL_H = 16


def c_string_bytes(text):
    """Extract and decode the first C string-literal initializer after '='."""
    start = text.index('=')
    out = bytearray()
    i = start
    n = len(text)
    in_str = False
    while i < n:
        ch = text[i]
        if not in_str:
            if ch == '"':
                in_str = True
            elif ch == ';':
                break
            i += 1
            continue
        if ch == '"':
            in_str = False
            i += 1
            continue
        if ch == '\\':
            nx = text[i + 1]
            if nx in '01234567':
                j = i + 1
                digits = ''
                while j < n and len(digits) < 3 and text[j] in '01234567':
                    digits += text[j]
                    j += 1
                out.append(int(digits, 8) & 0xFF)
                i = j
                continue
            esc = {'n': 10, 't': 9, 'r': 13, '"': 34, '\\': 92, "'": 39, '?': 63,
                   'a': 7, 'b': 8, 'f': 12, 'v': 11}
            out.append(esc[nx])
            i += 2
            continue
        out.append(ord(ch))
        i += 1
    return bytes(out)


class U8g2Font:
    def __init__(self, data):
        self.d = data
        h = data
        self.glyph_cnt = h[0]
        self.bbx_mode = h[1]
        self.bits_per_0 = h[2]
        self.bits_per_1 = h[3]
        self.bits_per_char_width = h[4]
        self.bits_per_char_height = h[5]
        self.bits_per_char_x = h[6]
        self.bits_per_char_y = h[7]
        self.bits_per_delta_x = h[8]
        self.max_char_width = h[9]
        self.max_char_height = h[10]
        self.x_offset = self.s8(h[11])
        self.y_offset = self.s8(h[12])
        self.ascent_A = self.s8(h[13])
        self.descent_g = self.s8(h[14])
        self.start_A = (h[17] << 8) | h[18]
        self.start_a = (h[19] << 8) | h[20]
        self.start_unicode = (h[21] << 8) | h[22]

    @staticmethod
    def s8(v):
        return v - 256 if v > 127 else v

    def glyph_data(self, enc):
        d = self.d
        p = 23
        if enc <= 255:
            if enc >= ord('a'):
                p += self.start_a
            elif enc >= ord('A'):
                p += self.start_A
            while True:
                if d[p + 1] == 0:
                    return None
                if d[p] == enc:
                    return p + 2
                p += d[p + 1]
        p += self.start_unicode
        lut = p
        while True:
            p += (d[lut] << 8) | d[lut + 1]
            e = (d[lut + 2] << 8) | d[lut + 3]
            lut += 4
            if e >= enc:
                break
        while True:
            e = (d[p] << 8) | d[p + 1]
            if e == 0:
                return None
            if e == enc:
                return p + 3
            p += d[p + 2]

    def decode(self, enc):
        """Return (advance, x, y_bottom, w, h, rows[list of str]) or None."""
        p = self.glyph_data(enc)
        if p is None:
            return None
        d = self.d
        state = {'ptr': p, 'bit': 0}

        def ubits(cnt):
            val = d[state['ptr']] >> state['bit']
            bp = state['bit'] + cnt
            if bp >= 8:
                s = 8 - state['bit']
                state['ptr'] += 1
                val |= d[state['ptr']] << s
                bp -= 8
            state['bit'] = bp
            return val & ((1 << cnt) - 1)

        def sbits(cnt):
            return ubits(cnt) - (1 << (cnt - 1))

        w = ubits(self.bits_per_char_width)
        h = ubits(self.bits_per_char_height)
        x = sbits(self.bits_per_char_x)
        y = sbits(self.bits_per_char_y)
        adv = sbits(self.bits_per_delta_x)
        pix = [[0] * w for _ in range(h)]
        if h > 0 and w > 0:
            cx = cy = 0

            def run(length, color):
                nonlocal cx, cy
                cnt = length
                while cnt > 0:
                    rem = w - cx
                    cur = min(cnt, rem)
                    if cy < h:
                        for k in range(cur):
                            pix[cy][cx + k] = color
                    if cnt < rem:
                        cx += cnt
                        return
                    cnt -= rem
                    cx = 0
                    cy += 1

            while True:
                a = ubits(self.bits_per_0)
                b = ubits(self.bits_per_1)
                while True:
                    run(a, 0)
                    run(b, 1)
                    if ubits(1) == 0:
                        break
                if cy >= h:
                    break
        return adv, x, y, w, h, pix


def render_cell(font, cp):
    """Render glyph into a CELL_H-tall cell; return (width, rows as int bitmasks)."""
    g = font.decode(cp)
    if g is None:
        return None
    adv, gx, gy, w, h, pix = g
    cell_w = 16 if (adv > 8 or gx + w > 8) else 8
    ascent = CELL_H + font.y_offset  # Unifont: 16 + (-2) = 14 px above baseline
    rows = [0] * CELL_H
    top = ascent - (h + gy)
    for r in range(h):
        cy = top + r
        if not 0 <= cy < CELL_H:
            continue
        for c in range(w):
            cx = gx + c
            if pix[r][c] and 0 <= cx < cell_w:
                rows[cy] |= 1 << (cell_w - 1 - cx)
    return cell_w, rows


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    src = open(sys.argv[1], encoding='latin-1').read()
    data = c_string_bytes(src)
    font = U8g2Font(data)
    if sys.argv[2] == '--show':
        for ch in sys.argv[3]:
            cell = render_cell(font, ord(ch))
            print(f'U+{ord(ch):04X} {ch!r}')
            if cell is None:
                print('  <missing>')
                continue
            w, rows = cell
            for r in rows:
                print('  ' + ''.join('#' if r & (1 << (w - 1 - b)) else '.' for b in range(w)))
        return 0

    # gfx.c finds a glyph by binary search: the table must be sorted
    cps = sorted({cp for lo, hi in RANGES for cp in range(lo, hi + 1)})
    glyphs = []
    missing = []
    for cp in cps:
        cell = render_cell(font, cp)
        if cell is None:
            missing.append(cp)
            continue
        glyphs.append((cp, cell[0], cell[1]))
    if missing:
        print('missing code points:', ' '.join(f'U+{c:04X}' for c in missing), file=sys.stderr)

    src_hash = hashlib.sha256(data).hexdigest()
    lines = []
    lines.append('/* GENERATED by tools/gen_font.py - do not edit by hand.')
    lines.append(' * Source: vendor Arduino_GFX 1.4.6 u8g2_font_unifont_h_utf8 (GNU Unifont).')
    lines.append(f' * Source font data SHA-256: {src_hash}')
    lines.append(' * Font license: SIL OFL 1.1 and GPLv2+ with GNU Font Embedding Exception.')
    lines.append(' * Copyright (C) 1998-2021 Roman Czyborra, Paul Hardy, Qianqian Fang,')
    lines.append(' * Andrew Miller, Johnnie Weaver, David Corbett, Nils Moskopp,')
    lines.append(' * Rebecca Bettencourt, et al.')
    lines.append(' */')
    lines.append('#include "font_unifont.h"')
    lines.append('')
    lines.append(f'const uint16_t font_unifont_count = {len(glyphs)};')
    lines.append('')
    lines.append('const font_glyph_t font_unifont_glyphs[] = {')
    offset = 0
    bitmap = []
    for cp, w, rows in glyphs:
        lines.append(f'    {{0x{cp:04X}, {w}, {offset}}},')
        bpr = w // 8
        for r in rows:
            for b in range(bpr - 1, -1, -1):
                bitmap.append((r >> (8 * b)) & 0xFF)
        offset += bpr * CELL_H
    lines.append('};')
    lines.append('')
    lines.append(f'const uint8_t font_unifont_bitmap[{len(bitmap)}] = {{')
    for i in range(0, len(bitmap), 16):
        lines.append('    ' + ', '.join(f'0x{b:02X}' for b in bitmap[i:i + 16]) + ',')
    lines.append('};')
    lines.append('')
    with open(sys.argv[2], 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines))
    print(f'wrote {len(glyphs)} glyphs, {len(bitmap)} bitmap bytes, {len(missing)} missing')
    return 0


if __name__ == '__main__':
    sys.exit(main())
