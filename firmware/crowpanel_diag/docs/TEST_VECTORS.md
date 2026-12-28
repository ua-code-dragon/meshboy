# Keyboard / UTF-8 test vectors

Editing model: **end-only** (append at the end; ⌫ removes the last complete
code point; no cursor). Limit: **64 code points and 192 UTF-8 bytes**
(`CFG_KBD_MAX_CPS`, `CFG_KBD_MAX_BYTES`); a key that would exceed either limit
is rejected as a whole and the counter line turns red ("LIMIT REACHED!").

## Reference phrase (operator procedure)

`Ґґ Єє Іі Її з'їв Meshboy-42?` — 28 code points, covers Ґ ґ Є є І і Ї ї, the
ASCII apostrophe, Latin upper/lower case, digits and punctuation.

1. Type the phrase. Make at least one deliberate typo and correct it with ⌫.
2. Switch layouts (УКР/LAT and ?123) as needed.
3. ENTER: the firmware compares code point by code point and shows MATCH or
   the index of the first mismatch.
4. When it matches, compare the screen with the reference line and tap
   *DISPLAY = REF* (or *MISMATCH*). PASS requires: automatic match + operator
   confirmation + ≥ 1 correction + ≥ 1 layout switch.

## Automated vectors (tests/test_crc_utf8.c)

| input | operation | expected |
|---|---|---|
| U+0490 Ґ | encode | `D2 90` |
| `C0 AF` | decode | rejected (overlong) |
| `ED A0 80` | decode | rejected (surrogate) |
| `D2` | decode | rejected (truncated) |
| Ґ є ' ї | append ×4 | 4 code points, 7 bytes |
| "Ґє'ї" | ⌫ | "Ґє'" (2-byte ї removed whole) |
| 'a' + U+1F600 | ⌫ | "a" (4-byte sequence removed whole) |
| 8 × 'x' with max 8 cps | append 'y' | rejected, overflow flag set |
| 8 × і (16 B) with max 16 B | append 'a' | rejected |
| 7 × і (14 B) | append ’ (3 B) | rejected (17 > 16); then 'a' accepted |
| "ҐҐҐҐҐ" (10 B) with max 8 B | append string | rejected atomically, buffer unchanged |
| reference phrase | count | 28 code points, valid UTF-8 |
| "з'їв" vs "з’їв" | first mismatch | index 1 (ASCII ' ≠ U+2019) |

The font (GNU Unifont subset, 253 glyphs) is checked at runtime: the keyboard
footer reports "Glyph coverage: all keys OK" or a warning listing missing
glyphs (missing glyphs render as U+FFFD).
