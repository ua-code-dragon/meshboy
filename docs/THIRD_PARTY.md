# Third-party work

## Included in this repository

| File in `firmware/crowpanel_diag/` | Origin | Licence |
|---|---|---|
| `third_party/fatfs/ffconf.h` | Configuration file of [FatFs](http://elm-chan.org/fsw/ff/), © ChaN, changed for this project | BSD-style, see [LICENSE.txt](../firmware/crowpanel_diag/third_party/fatfs/LICENSE.txt) |
| `src/gfx/font_unifont.c` | Part of [GNU Unifont](https://unifoundry.com/unifont/), © Roman Czyborra, Paul Hardy, Qianqian Fang, Andrew Miller, Johnnie Weaver, David Corbett, Nils Moskopp, Rebecca Bettencourt and others | SIL OFL 1.1, or GPLv2+ with the GNU Font Embedding Exception |
| `pico_sdk_import.cmake` | [Pico SDK](https://github.com/raspberrypi/pico-sdk), © Raspberry Pi (Trading) Ltd. | BSD-3-Clause, text in the file |
| `src/hal/lcd_ili9488.c`: display start-up sequence. Touch: command sequence and pressure formula | [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI), © 2023 Bodmer | FreeBSD licence, below |

## Downloaded by the Makefile

| Library | Licence |
|---|---|
| Pico SDK, picotool | BSD-3-Clause |
| TinyUSB | MIT |
| FatFs | BSD-style |

## TFT_eSPI licence

> Software License Agreement (FreeBSD License)
>
> Copyright (c) 2023 Bodmer (<https://github.com/Bodmer>)
>
> All rights reserved.
>
> Redistribution and use in source and binary forms, with or without
> modification, are permitted provided that the following conditions are met:
>
> 1. Redistributions of source code must retain the above copyright notice, this
>    list of conditions and the following disclaimer.
> 2. Redistributions in binary form must reproduce the above copyright notice,
>    this list of conditions and the following disclaimer in the documentation
>    and/or other materials provided with the distribution.
>
> THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
> ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
> WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
> DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR
> ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
> (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
> LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
> ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
> (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
> SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
>
> The views and conclusions contained in the software and documentation are those
> of the authors and should not be interpreted as representing official policies,
> either expressed or implied, of the FreeBSD Project.

## Trademarks

Fallout and Pip-Boy belong to Bethesda Softworks / ZeniMax Media. Game Boy
belongs to Nintendo. Meshtastic is a trademark of Meshtastic LLC. They are named
here only to describe what inspired the project and what it works with. Meshboy
is not connected with or endorsed by these companies.
