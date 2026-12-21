#ifndef LANG_LANG_H
#define LANG_LANG_H
/*
 * On-screen text. Every text the display shows is a string literal macro
 * TXT_..., defined once per language: en.h (English, the default) and uk.h
 * (Ukrainian). The language is chosen when the firmware is built:
 *
 *     make firmware                      English
 *     MESHBOY_LANG=uk make firmware      Ukrainian
 *
 * Only the chosen language is compiled in. Because the texts are literals they
 * work in static tables, the compiler checks their printf formats against the
 * arguments, and a text missing in one language stops the build.
 * tools/check_lang.py checks the two files against each other (same keys, same
 * printf conversions, glyphs in the font, room on the screen); it runs with
 * `make test`. The rules for editing the files are at the top of en.h.
 *
 * The USB console, the reports and the files written to the SD card stay in
 * English in both languages: scripts and tests read them.
 */
#if defined(MB_LANG_UK)
#include "uk.h"
#define LANG_CODE "uk"
#else
#include "en.h"
#define LANG_CODE "en"
#endif
#endif
