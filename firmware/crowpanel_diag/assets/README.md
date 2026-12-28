# Mascot art

`mascot_kozak.svg` is the MESHBOY-DIAG mascot, a Cossack with his thumb up,
**generated for this project** (2026-12-20). `mascot_kozak.png` is the same
picture as a bitmap.

The display board cannot draw an SVG or PNG file itself. `tools/gen_image.py`
turns the picture into two small C files, which are built into the firmware:

| File | Max size, px | Where it appears |
|---|---|---|
| `src/gfx/img_mascot_splash.c` | 184 × 320 | boot screen, right of the text |
| `src/gfx/img_mascot_saver.c` | 128 × 190 | screensaver and the game title screen |

There are two ways to make them. **The firmware now uses the SVG.**

| | SVG | PNG |
|---|---|---|
| Command | `make art-svg` | `make art-png` |
| Source | `assets/mascot_kozak.svg` | `assets/mascot_kozak.png` |
| Good for | Drawings: sharp at any size, easy to edit | Photos, painted or generated pictures, and SVG files that come out wrong |

Both commands write the same two C files, so the last one used wins. They need
ImageMagick 7 (`make tools-optional`). A normal build does not, because the C
files are committed.

## Way 1: apply the SVG

Run in the repository root:

```bash
make art-svg
```

```bash
make firmware test
```

To use a new drawing, either replace `assets/mascot_kozak.svg` or put the file in
`assets/` and name it in the command:

```bash
make art-svg ART_SVG=assets/new.svg SPLASH_SIZE=184x162 SAVER_SIZE=128x112
```

How to prepare the SVG:

- **Black background, grey picture.** Black means off and white means full green,
  with 16 levels in between. The green colour is added by the firmware.
- If the drawing is already green, add
  `ART_SVG_FLAGS="--trim 8 --channel g --auto-level"`.
- Use simple shapes and fills. ImageMagick's built-in SVG renderer ignores some
  features. In our mascot it ignores the clipping of the fine scanline texture,
  so `make art-svg` leaves the element `crt-scanline-texture` out. The firmware
  draws its own scanlines on the boot screen.
- To leave out other elements, give their ids: `ART_HIDE="id1 id2"`.
- Compare the previews with the SVG in a browser. If they differ, export the
  drawing to PNG from the browser or a drawing program and use way 2.

## Way 2: convert a PNG

Run in the repository root:

```bash
make art-png
```

```bash
make firmware test
```

For a new picture, replace `assets/mascot_kozak.png` or name the file. JPG and
WebP work too:

```bash
make art-png ART_PNG=assets/new.png SPLASH_SIZE=184x162 SAVER_SIZE=128x112
```

The default options suit a grey or green picture on a black background. For
others, set `ART_PNG_FLAGS`:

| Picture | `ART_PNG_FLAGS` |
|---|---|
| Grey or green on black (default) | `"--trim 8 --channel g --auto-level"` |
| Full colour on black | `"--trim 8 --auto-level"` |
| Black lines on white | `"--invert"` |

## Options

| Option of `gen_image.py` | Meaning |
|---|---|
| `--size WxH` | Size in pixels. The picture is fitted inside and centred, the rest stays black |
| `--trim 8` | First crop the dark border. 8 is the allowed difference from black, in % |
| `--channel g` | Take brightness from the green channel, for green pictures |
| `--auto-level` | Make the brightest pixel full green |
| `--invert` | Swap dark and light |
| `--hide ID` | Leave out an SVG element. Can be repeated |
| `--preview FILE` | Save a PNG that shows the result in display colours |

### Choose the size

The sizes must have the proportions of the cropped picture and stay within the
limits in the first table. With wrong proportions the picture still works, but it
comes out smaller than it could be. To get the cropped size, run in this folder:

```bash
magick mascot_kozak.png -fuzz 8% -trim -format "%wx%h\n" info:
```

Now calculate the height for each width. The current mascot is 786x817, so:

- boot screen: 184 × 817 / 786 = 191, `SPLASH_SIZE=184x191`
- screensaver: 128 × 817 / 786 = 133, `SAVER_SIZE=128x133`

If the height is over the limit, start from the height instead. When the new
picture replaces the project mascot, change both sizes in the
[Makefile](../../../Makefile).

## Check the result

1. Open the previews
   [mascot_splash.png](../docs/sim-screens/mascot_splash.png) and
   [mascot_saver.png](../docs/sim-screens/mascot_saver.png). Both commands
   update them.
2. Run `make test`. The unit tests check the size, length and checksum of both
   images. The simulator saves the real screens to `tests/sim/out/`:
   `00_splash.png`, `33_game_title.png` and `42_screensaver.png`.
3. Run `make firmware`. The new picture changes the build ID.
4. Load the firmware with `make flash` and look at the boot screen.

### If the background is not black

`gen_image.py` then prints a warning, and the picture would show as a grey box.

- **SVG:** an element covers the whole canvas, or the renderer ignored its
  clipping. Remove the element, or leave it out with `ART_HIDE`.
- **PNG with a light background:** use `--invert` for dark lines on white.
  Otherwise make the background black in an image editor.

## Rights

Use only pictures you have the right to use. If a picture is based on someone
else's characters, keep the firmware with it on your own device and do not
publish it.
