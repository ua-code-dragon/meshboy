#!/usr/bin/env python3
"""Check the on-screen text tables of both firmwares (src/lang).

Every key must exist in English and in every translation, with the same printf
conversions in the same order, only glyphs the font has, and no wider than the
room the English line allows (its "max N" note, else the English text itself).
Also catches: Latin letters inside a Cyrillic word (a Latin "i" or "a" typed for
the Cyrillic one), Russian-only letters in the Ukrainian text, a text left in
English without the "same" note, keys no source file uses, keys defined twice.

Usage (from anywhere):  python3 -I tools/check_lang.py [-v]
Exit status 1 when anything is wrong.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DIAG = os.path.dirname(HERE)
MAIN = os.path.join(os.path.dirname(DIAG), "main")
FONT = os.path.join(DIAG, "src", "gfx", "font_unifont.c")

# (name, English file, translations, source trees that may use the keys)
TABLES = [
    ("diag", os.path.join(DIAG, "src/lang/en.h"),
     {"uk": os.path.join(DIAG, "src/lang/uk.h")},
     [os.path.join(DIAG, "src"), os.path.join(MAIN, "src")]),
    ("main", os.path.join(MAIN, "src/lang/mb_en.h"),
     {"uk": os.path.join(MAIN, "src/lang/mb_uk.h")},
     [os.path.join(MAIN, "src")]),
]

DEFINE = re.compile(r'^\s*#\s*define\s+(TXT_[A-Z0-9_]+)\s+(.*)$')
INCLUDE = re.compile(r'^\s*#\s*include\s+"([^"]+)"')
CONV = re.compile(r'%(?:%|[-+ #0]*(\*|\d+)?(?:\.(\*|\d+))?(hh|h|ll|l|j|z|t|L)?([diouxXeEfgGcspn]))')
RUSSIAN = set("ыЫэЭъЪёЁ")


def font_widths():
    text = open(FONT, encoding="utf-8").read()
    pairs = [(int(cp, 16), int(w)) for cp, w in re.findall(r'\{0x([0-9A-Fa-f]{4,6}), (\d+),', text)]
    cps = [cp for cp, _ in pairs]
    if cps != sorted(cps):
        # gfx.c looks glyphs up by binary search: a glyph out of order is never found
        bad = next(f"U+{a:04X} before U+{b:04X}" for a, b in zip(cps, cps[1:]) if a > b)
        sys.exit(f"check_lang: {os.path.relpath(FONT, DIAG)} is not sorted ({bad}): fix tools/gen_font.py")
    return dict(pairs)


def parse_literals(rest, where):
    """C string literals (joined) and the comment notes after them."""
    out = bytearray()
    i, n = 0, len(rest)
    notes = []
    while i < n:
        c = rest[i]
        if c.isspace():
            i += 1
        elif c == '"':
            i += 1
            while True:
                if i >= n:
                    raise ValueError(f"{where}: unterminated string")
                c = rest[i]
                if c == '"':
                    i += 1
                    break
                if c == '\\':
                    e = rest[i + 1]
                    if e == 'x':
                        j = i + 2
                        while j < n and rest[j] in "0123456789abcdefABCDEF":
                            j += 1
                        v = int(rest[i + 2:j], 16)
                        if v > 0xFF:
                            raise ValueError(f"{where}: \\x escape runs into the next letter; split the literal")
                        out.append(v)
                        i = j
                    elif e in "01234567":
                        j = i + 1
                        while j < n and j < i + 4 and rest[j] in "01234567":
                            j += 1
                        out.append(int(rest[i + 1:j], 8) & 0xFF)
                        i = j
                    else:
                        out += {'n': b'\n', 't': b'\t', '\\': b'\\', '"': b'"', "'": b"'",
                                'r': b'\r', '0': b'\0'}.get(e, None) or b''
                        if e not in "nt\\\"'r0":
                            raise ValueError(f"{where}: unknown escape \\{e}")
                        i += 2
                else:
                    out += c.encode("utf-8")
                    i += 1
        elif rest.startswith("/*", i):
            j = rest.find("*/", i)
            if j < 0:
                raise ValueError(f"{where}: unterminated comment")
            notes.append(rest[i + 2:j].strip())
            i = j + 2
        elif rest.startswith("//", i):
            notes.append(rest[i + 2:].strip())
            break
        else:
            raise ValueError(f"{where}: only string literals may follow the key, found {rest[i:]!r}")
    try:
        text = out.decode("utf-8")
    except UnicodeDecodeError:
        raise ValueError(f"{where}: not valid UTF-8")
    return text, notes


def read_table(path, seen=None):
    """Ordered dict key -> (text, notes, where), following #include of parts."""
    seen = seen if seen is not None else set()
    keys = {}
    errors = []
    for no, line in enumerate(open(path, encoding="utf-8"), 1):
        where = f"{os.path.relpath(path, os.path.dirname(DIAG))}:{no}"
        m = INCLUDE.match(line)
        if m:
            sub = os.path.join(os.path.dirname(path), m.group(1))
            if os.path.exists(sub) and sub not in seen:
                seen.add(sub)
                k, e = read_table(sub, seen)
                for key, v in k.items():
                    if key in keys:
                        errors.append(f"{v[2]}: {key} defined twice (also {keys[key][2]})")
                    keys[key] = v
                errors += e
            continue
        m = DEFINE.match(line)
        if not m:
            if re.match(r'^\s*#\s*define\s+TXT', line):
                errors.append(f"{where}: cannot read this define")
            continue
        key = m.group(1)
        try:
            text, notes = parse_literals(m.group(2), where)
        except ValueError as e:
            errors.append(str(e))
            continue
        if key in keys:
            errors.append(f"{where}: {key} defined twice (also {keys[key][2]})")
        keys[key] = (text, notes, where)
    return keys, errors


def conversions(s):
    return [m.group(0) and (m.group(1) == '*', m.group(2) == '*', m.group(3) or '', m.group(4))
            for m in CONV.finditer(s) if m.group(0) != '%%']


def strip_conversions(s):
    return CONV.sub(lambda m: '%' if m.group(0) == '%%' else '', s)


def width(s, widths):
    """Widest line in 8-px columns; unknown glyphs count as one column."""
    best = 0
    for line in strip_conversions(s).split('\n'):
        best = max(best, sum(widths.get(ord(ch), 8) for ch in line) // 8)
    return best


def note_max(notes):
    for n in notes:
        m = re.fullmatch(r'max\s+(\d+)', n)
        if m:
            return int(m.group(1))
    return None


def mixed_words(s):
    bad = []
    for w in re.findall(r"[^\W\d_]+", strip_conversions(s)):
        lat = any('a' <= c.lower() <= 'z' for c in w)
        cyr = any('\u0400' <= c <= '\u04ff' for c in w)
        if lat and cyr:
            bad.append(w)
    return bad


def used_keys(trees):
    pat = re.compile(r'\bTXT_[A-Z0-9_]+\b')
    used = set()
    for tree in trees:
        for root, dirs, files in os.walk(tree):
            if os.path.basename(root) == "lang" or "/lang/" in root + "/":
                continue
            for f in files:
                if f.endswith((".c", ".h", ".cpp")):
                    used |= set(pat.findall(open(os.path.join(root, f), encoding="utf-8",
                                                 errors="replace").read()))
    return used


def main():
    verbose = "-v" in sys.argv
    widths = font_widths()
    problems = []
    all_keys = {}
    total = 0
    for name, en_path, langs, trees in TABLES:
        en, errs = read_table(en_path)
        problems += errs
        for key, v in en.items():
            if key in all_keys:
                problems.append(f"{v[2]}: {key} is also in the {all_keys[key]} table")
            all_keys[key] = name
        used = used_keys(trees)
        for key, (text, notes, where) in en.items():
            if key not in used:
                problems.append(f"{where}: {key} is used nowhere")
            for ch in text:
                if ord(ch) >= 0x20 and ord(ch) not in widths:
                    problems.append(f"{where}: {key}: the font has no glyph U+{ord(ch):04X} {ch!r}")
        for code, path in langs.items():
            tr, errs = read_table(path)
            problems += errs
            for key in en:
                if key not in tr:
                    problems.append(f"{os.path.relpath(path, os.path.dirname(DIAG))}: {key} missing")
            for key, (text, notes, where) in tr.items():
                if key not in en:
                    problems.append(f"{where}: {key} is not in {os.path.basename(en_path)}")
                    continue
                etext, enotes, ewhere = en[key]
                if conversions(text) != conversions(etext):
                    problems.append(f"{where}: {key}: printf conversions differ from English "
                                    f"({''.join(m.group(0) for m in CONV.finditer(etext))!r} vs "
                                    f"{''.join(m.group(0) for m in CONV.finditer(text))!r})")
                for ch in text:
                    if ord(ch) >= 0x20 and ord(ch) not in widths:
                        problems.append(f"{where}: {key}: the font has no glyph U+{ord(ch):04X} {ch!r}")
                    if code == "uk" and ch in RUSSIAN:
                        problems.append(f"{where}: {key}: {ch!r} is not a Ukrainian letter")
                for w in mixed_words(text):
                    problems.append(f"{where}: {key}: Latin and Cyrillic letters in one word: {w!r}")
                if "wrap" not in enotes:
                    room = note_max(enotes)
                    room = room if room is not None else width(etext, widths)
                    w = width(text, widths)
                    if w > room:
                        problems.append(f"{where}: {key}: {w} columns, room for {room} "
                                        f"(English {width(etext, widths)}): {text!r}")
                if (text == etext and re.search(r'[A-Za-z]{2}', strip_conversions(text))
                        and "same" not in notes):
                    problems.append(f"{where}: {key}: still English (mark it /* same */ if meant): {text!r}")
                if verbose and text != etext:
                    print(f"{key:32} {etext!r}\n{'':32} {text!r}")
            total += len(tr)
    for p in problems:
        print(p)
    print(f"check_lang: {len(all_keys)} keys, {total} translations, {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
