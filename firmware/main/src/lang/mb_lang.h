#ifndef MB_LANG_H
#define MB_LANG_H
/*
 * On-screen text of the main firmware: its own texts in mb_en.h and mb_uk.h,
 * and the texts of the pages it shares with the diagnostic firmware
 * (crowpanel_diag/src/lang). The language is chosen when building:
 * MESHBOY_LANG=uk make main. The rules are at the top of
 * crowpanel_diag/src/lang/en.h.
 */
#include "lang/lang.h"
#if defined(MB_LANG_UK)
#include "mb_uk.h"
#else
#include "mb_en.h"
#endif
#endif
