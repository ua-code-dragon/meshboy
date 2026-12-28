#ifndef MB_MAIN_CONFIG_H
#define MB_MAIN_CONFIG_H
/* Settings of the main firmware. The test pages shared with the diagnostic
 * firmware keep its values; what differs is redefined here. */
#include "../../crowpanel_diag/src/config.h"

#undef FW_NAME
#undef FW_VERSION
#define FW_NAME "MESHBOY"
#define FW_VERSION "0.2.0"

/* A full AD KEY calibration logs about 7200 samples; 12 bytes each. Cut from
 * 8192 to leave RAM for the chat history and the checkers program. */
#undef CFG_ADK_LOG_ENTRIES
#define CFG_ADK_LOG_ENTRIES 7424

/* ---- Link to the ThinkNode M2 (UART1, see docs/WIRING.md) --------------- */
#define CFG_LINK_UART uart1
#define CFG_LINK_TX 4              /* GP4, J2 contact 5 */
#define CFG_LINK_RX 5              /* GP5, J2 contact 6 */
#define CFG_LINK_BAUD 115200
#define CFG_LINK_UP_MS 50          /* RX steadily high: the radio drives the line */
#define CFG_LINK_DOWN_MS 600       /* RX never high for this long: no radio */

/* ---- Buttons ------------------------------------------------------------ */
/* Three neighbours on header J2, each button between its pin and GND, internal
 * pull-ups (docs/WIRING.md). Debounce time: CFG_DBTN_DEBOUNCE_MS. */
#define CFG_BTN_A 6                /* J2 contact 7: FIRE, OK */
#define CFG_BTN_B 7                /* J2 contact 8: BOMB, back */
#define CFG_BTN_MODE 19            /* J2 contact 9: CONFIG, CHAT, GAMES in turn */
/* The other free pins of J2: 6 BUTTONS reads them to find a misplaced wire. */
#define CFG_FREE_PINS {2, 3, 20, 21, 27, 28}

/* ---- User interface ------------------------------------------------------ */
#define CFG_TOAST_MS 4000
#endif
