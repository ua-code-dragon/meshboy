#!/usr/bin/env python3
"""Convert the simulator's PPM screenshots to PNG (pure Python, zlib)."""
import struct, sys, zlib, pathlib

def ppm_to_png(src, dst):
    data = pathlib.Path(src).read_bytes()
    parts = data.split(b'\n', 3)
    w, h = map(int, parts[1].split())
    pix = parts[3]
    raw = b''.join(b'\x00' + pix[y * w * 3:(y + 1) * w * 3] for y in range(h))
    def chunk(t, d):
        c = struct.pack('>I', len(d)) + t + d
        return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b'')
    pathlib.Path(dst).write_bytes(png)

for f in sorted(pathlib.Path(sys.argv[1]).glob('*.ppm')):
    ppm_to_png(f, f.with_suffix('.png'))
    f.unlink()
