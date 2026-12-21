#!/usr/bin/env python3
"""
Convert an image (SVG, PNG, JPG, ...) into a compressed 16-level phosphor
bitmap for MESHBOY-DIAG (splash screen / screensaver art).

    SVG  python3 tools/gen_image.py assets/mascot_kozak.svg --name mascot_splash \
             --size 184x191 --trim 8 --hide crt-scanline-texture
    PNG  python3 tools/gen_image.py assets/mascot_kozak.png --name mascot_splash \
             --size 184x191 --trim 8 --channel g --auto-level

`make art-svg` and `make art-png` in the repository root run these for both
firmware images. See assets/README.md.

Requires ImageMagick 7 (`magick`) on PATH for rasterising and resizing; the
generated C file is checked in, so building the firmware does NOT need it.

Pipeline: rasterise on black -> fit inside WxH (aspect kept, centred, black
padding) -> 8-bit grey -> 16 levels (0 = off, 15 = full C_FG green) ->
run-length encode.

Stream format (decoded by src/core/img_rle.c): one byte per run,
    byte = ((run_length - 1) << 4) | level      run_length 1..16
Runs continue across rows. The decoded level stream (1 byte per pixel) has a
CRC-32 (IEEE) stored with the image, checked by the host unit tests.

Use --invert for black-on-white line art (so lines become bright).
For colour pictures: --trim 8 crops the black border, --channel g takes the
green channel of green-tinted art, --auto-level stretches it to full range.
Use --hide ID (SVG only, repeatable) to leave elements out. ImageMagick's
built-in SVG renderer ignores some features, such as a clip-path on a rectangle
filled with a pattern: the mascot's scanline texture would cover the whole
picture and turn the black background grey.
"""
import argparse
import hashlib
import os
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
import zlib

SVG_NS = "http://www.w3.org/2000/svg"
# Must match gfx_image() in src/gfx/gfx.c: level L scales C_FG (0x33,0xFF,0x66).
FG = (0x33, 0xFF, 0x66)
# Darker than this becomes level 0 (off).
BLACK_LIMIT = 0.5 / 15


def palette(level):
    return tuple((c * level + 7) // 15 for c in FG)


def rasterise(src, w, h, hide, trim=None, channel=None, auto_level=False, invert=False):
    path = src
    tmp = None
    if hide:
        if not src.lower().endswith(".svg"):
            sys.exit("--hide only works with SVG input")
        ET.register_namespace("", SVG_NS)
        tree = ET.parse(src)
        removed = 0
        for parent in tree.iter():
            for child in list(parent):
                if child.get("id") in hide:
                    parent.remove(child)
                    removed += 1
        if removed != len(hide):
            ids = sorted(e.get("id") for e in tree.iter() if e.get("id"))
            sys.exit(f"--hide: found {removed} of {len(hide)} ids {hide} in {src}.\n"
                     f"Other ids in the file: {', '.join(ids) or 'none'}")
        tmp = tempfile.NamedTemporaryFile(suffix=".svg", delete=False)
        tree.write(tmp, encoding="utf-8", xml_declaration=True)
        tmp.close()
        path = tmp.name
    # Darkest corner of the whole picture, before cropping -> stderr. Measured on
    # a small copy, so that each corner is an average and not a single pixel.
    corners = "%[fx:min(min(p{0,0}.intensity,p{w-1,0}.intensity)," \
              "min(p{0,h-1}.intensity,p{w-1,h-1}.intensity))]\n"
    cmd = ["magick", "-background", "black", "-density", "144", path, "-flatten",
           "(", "+clone", "-resize", "32x32!", "-format", corners, "-write", "info:fd:2",
           "+delete", ")"]
    if trim is not None:
        cmd += ["-fuzz", f"{trim}%", "-trim", "+repage"]
    # Resizing overshoots around sharp edges. Without -clamp the negative values
    # would make -auto-level lift the black background to level 1.
    cmd += ["-resize", f"{w}x{h}", "-clamp", "-gravity", "center", "-extent", f"{w}x{h}"]
    if channel:
        # A greyscale file has no separate green channel: convert to RGB first.
        cmd += ["-colorspace", "sRGB", "-type", "TrueColor",
                "-channel", channel.upper(), "-separate", "+channel"]
    else:
        cmd += ["-colorspace", "Gray"]
    if auto_level:
        cmd += ["-auto-level"]
    cmd += ["-depth", "8", "gray:-"]
    try:
        run = subprocess.run(cmd, capture_output=True)
    finally:
        if tmp:
            os.unlink(tmp.name)
    messages = run.stderr.decode(errors="replace").strip()
    if run.returncode:
        sys.exit(f"magick failed: {messages}")
    raw = run.stdout
    corner = float(messages.split("\n")[0])
    if corner > BLACK_LIMIT and not invert:
        print(f"WARNING: the background of {src} is not black (brightness {corner:.0%}); it will "
              "show as a grey box.\n         See \"If the background is not black\" in "
              "assets/README.md.", file=sys.stderr)
    if len(raw) != w * h:
        sys.exit(f"magick returned {len(raw)} bytes, expected {w * h}")
    return raw


def rle_encode(levels):
    out = bytearray()
    i, n = 0, len(levels)
    while i < n:
        v = levels[i]
        run = 1
        while i + run < n and run < 16 and levels[i + run] == v:
            run += 1
        out.append(((run - 1) << 4) | v)
        i += run
    return bytes(out)


def rle_decode(data, total):
    out = bytearray()
    for b in data:
        out += bytes([b & 15]) * ((b >> 4) + 1)
    if len(out) != total:
        raise ValueError(f"decoded {len(out)} px, expected {total}")
    return bytes(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("src")
    ap.add_argument("--name", required=True, help="C identifier suffix: img_<name>")
    ap.add_argument("--size", required=True, help="WxH in pixels (max 480x320)")
    ap.add_argument("--hide", action="append", default=[], help="SVG element id to drop")
    ap.add_argument("--invert", action="store_true", help="dark lines on light background")
    ap.add_argument("--trim", type=float, metavar="FUZZ%",
                    help="crop the dark border first (colour distance from black, in %%)")
    ap.add_argument("--channel", choices=["r", "g", "b"],
                    help="use one colour channel as brightness (e.g. g for green-tinted art)")
    ap.add_argument("--auto-level", action="store_true",
                    help="stretch brightness so the brightest pixel is full green")
    ap.add_argument("--out-dir", default=os.path.join(os.path.dirname(__file__), "..", "src", "gfx"))
    ap.add_argument("--preview", help="also write a PNG rendered with the firmware palette")
    a = ap.parse_args()

    w, h = (int(v) for v in a.size.lower().split("x"))
    if not (0 < w <= 480 and 0 < h <= 320):
        sys.exit("size must fit the 480x320 screen")
    raw = rasterise(a.src, w, h, a.hide, a.trim, a.channel, a.auto_level, a.invert)
    levels = bytes((v * 15 + 127) // 255 for v in raw)
    if a.invert:
        levels = bytes(15 - v for v in levels)
    if not any(levels):
        sys.exit(f"{a.src}: the result is completely black, nothing written. Check the picture and the options.")
    rle = rle_encode(levels)
    assert rle_decode(rle, w * h) == levels
    crc = zlib.crc32(levels) & 0xFFFFFFFF
    src_sha = hashlib.sha256(open(a.src, "rb").read()).hexdigest()

    rel_src = os.path.relpath(a.src, os.path.join(os.path.dirname(__file__), ".."))
    args = f"--name {a.name} --size {w}x{h}" + "".join(f" --hide {x}" for x in a.hide) + \
        (" --invert" if a.invert else "") + \
        (f" --trim {a.trim:g}" if a.trim is not None else "") + \
        (f" --channel {a.channel}" if a.channel else "") + \
        (" --auto-level" if a.auto_level else "")
    lines = [
        f"/* GENERATED by tools/gen_image.py - do not edit.",
        f" *   python3 tools/gen_image.py {rel_src} {args}",
        f" * source sha256 {src_sha}",
        f" * {w}x{h} px, 16 levels, {len(rle)} bytes RLE ({w * h // 2} bytes as raw 4 bpp) */",
        '#include "gfx/images.h"',
        "",
        f"static const uint8_t k_rle[{len(rle)}] = {{",
    ]
    for i in range(0, len(rle), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in rle[i:i + 16]) + ",")
    lines += ["};", "",
              f"const img_t img_{a.name} = {{{w}, {h}, {len(rle)}u, 0x{crc:08X}u, k_rle}};", ""]
    out_c = os.path.join(a.out_dir, f"img_{a.name}.c")
    with open(out_c, "w") as f:
        f.write("\n".join(lines))
    print(f"{out_c}: {w}x{h}, {len(rle)} bytes, crc32 {crc:08X}")

    if a.preview:
        rgb = b"".join(bytes(palette(v)) for v in levels)
        subprocess.run(["magick", "-size", f"{w}x{h}", "-depth", "8", "rgb:-", a.preview],
                       input=rgb, check=True)
        print(f"preview {a.preview}")


if __name__ == "__main__":
    main()
