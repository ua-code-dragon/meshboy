#ifndef MB_EN_H
#define MB_EN_H
/* English on-screen text of the main firmware. Pair: mb_uk.h. Rules: top of
 * crowpanel_diag/src/lang/en.h. */

/* ------------------------------------------------------- main.c */
/* toast, 464 px: 58 columns; %s is a boot step name (English, the [boot] log) */
#define TXT_MAPP_RESTARTED "Restarted by itself: it had stopped at \"%s\"." /* max 44 */

/* ------------------------------------------------- ui/page_comm.c */
/* page titles in the header: from x=94 to the radio status (x=264 at most) */
#define TXT_COMM_TITLE "10 COMMUNICATOR" /* max 20 */
/* row names, 84 px. NICKNAME and CHANNEL are also keyboard titles. */
#define TXT_COMM_NICK "NICKNAME" /* max 10 */
#define TXT_COMM_CHANNEL "CHANNEL" /* max 10 */
#define TXT_COMM_KEY "KEY" /* max 10 */
#define TXT_COMM_REGION "REGION" /* max 10 */
#define TXT_COMM_SPEED "SPEED" /* max 10 */
#define TXT_COMM_ZONE "TIME ZONE" /* max 10 */
#define TXT_COMM_CLOCK "CLOCK" /* max 10 */
/* row values, 374 px: 46 columns. After the factory nickname (7): */
#define TXT_COMM_NICK_TAP "  (tap to choose yours)" /* max 39 */
/* key row: name, format, 8 hex digits together 46 columns */
#define TXT_COMM_KEY_FMT "%s, check code %s" /* max 16 */
#define TXT_COMM_KEY_STD "standard Meshboy key" /* max 22 */
#define TXT_COMM_KEY_PHRASE "from your phrase" /* max 22 */
#define TXT_COMM_ZONE_FMT "UTC%+d:%02d"
/* clock row, after the time and 2 spaces */
#define TXT_COMM_CLK_NONE "not set (tap to set)" /* max 39 */
#define TXT_COMM_CLK_FRIEND "from a friend" /* max 39 */
#define TXT_COMM_CLK_RADIO "from the radio" /* max 39 */
#define TXT_COMM_CLK_HAND "set by hand" /* max 39 */
/* buttons 100, 236 and 128 px */
#define TXT_COMM_SAVE "SAVE" /* max 12 */
#define TXT_COMM_WRITE "SAVE + WRITE TO RADIO" /* max 29 */
#define TXT_COMM_READ "READ RADIO" /* max 15 */
/* status lines, 464 px: 58 columns */
#define TXT_COMM_RADIO_ID "Radio !%08lx, Meshtastic %s"
/* DIFF and the four names after it share the 58 columns */
#define TXT_COMM_DIFF "Different in the radio:%s" /* max 20 */
#define TXT_COMM_DIFF_NAME " name" /* max 5 */
#define TXT_COMM_DIFF_LORA " region/speed" /* max 17 */
#define TXT_COMM_DIFF_ROLE " role" /* max 5 */
#define TXT_COMM_DIFF_CHANNEL " channel/key" /* max 11 */
#define TXT_COMM_SAME "The radio has these settings.%s" /* max 58 */
#define TXT_COMM_RADIO_ST "Radio: %s"
#define TXT_COMM_NO_RADIO "not connected, see 12 WIRING" /* max 51 */
#define TXT_COMM_CHANGED "Changed, not saved yet." /* max 58 */
#define TXT_COMM_STD_KEY "Standard key, not secret. Tap KEY for your own phrase." /* max 58 */
#define TXT_COMM_NICK_BAD "A nickname needs 1 to 10 letters." /* max 58 */
#define TXT_COMM_PHRASE_SET "Use the same phrase in every device. Codes must match." /* max 58 */
#define TXT_COMM_PHRASE_SHORT "Too short: take at least 8 characters, better a sentence." /* max 58 */
#define TXT_COMM_CLOCK_SET "Clock set." /* max 58 */
#define TXT_COMM_CLOCK_BAD "Write the time like 18:05." /* max 58 */
#define TXT_COMM_REGION_NOTE "Every device needs the same region, legal where you live." /* max 58 */
#define TXT_COMM_SAVED "Saved." /* max 58 */
#define TXT_COMM_NOT_SAVED "NOT saved: flash write failed." /* max 58 */
/* keyboard page (page_kbd.c): title in the header, hint 464 px */
#define TXT_COMM_NICK_HINT "Your name in the chat and in games, up to 10 letters." /* max 58 */
#define TXT_COMM_CHANNEL_HINT "The same in every device. Up to 11 Latin letters." /* max 58 */
#define TXT_COMM_PHRASE_TITLE "SECRET PHRASE" /* max 20 */
#define TXT_COMM_PHRASE_HINT "8+ characters, same everywhere. Empty: standard key." /* max 58 */
#define TXT_COMM_CLOCK_TITLE "TIME NOW" /* max 20 */
#define TXT_COMM_CLOCK_HINT "For example 18:05" /* max 58 */

/* ------------------------------------------------- ui/page_link.c */
#define TXT_LINK_TITLE "11 RADIO LINK" /* max 20 */
/* buttons 232 px */
#define TXT_LINK_LOOP "LOOPBACK TEST" /* max 28 */
#define TXT_LINK_STOP "STOP THE TEST" /* max 28 */
#define TXT_LINK_RECONNECT "CONNECT AGAIN" /* max 28 */
/* lines 464 px: 58 columns. LINE and its value share them. */
#define TXT_LINK_LINE "Line GP5: %s" /* max 11 */
#define TXT_LINK_LINE_UP "the radio is driving it" /* max 47 */
#define TXT_LINK_LINE_DOWN "silent - radio off, wire, or serial module off" /* max 47 */
#define TXT_LINK_STATE "Connection: %s"
/* the radio's long name and version take the rest */
#define TXT_LINK_NODE "Node !%08lx \"%s\", Meshtastic %s" /* max 23 */
#define TXT_LINK_CHANNEL "Channel \"%s\", %s, %s, %lu hops" /* max 24 */
#define TXT_LINK_SERIAL "Serial module RX IO%lu TX IO%lu%s%s"
#define TXT_LINK_POWER_SAVING "  ! POWER SAVING IS ON"
#define TXT_LINK_MANAGED "  ! MANAGED" /* max 12 */
#define TXT_LINK_SETUP "One-time setup of the radio over USB: see 12 WIRING." /* max 58 */
/* counters: the numbers take the rest of the 58 columns */
#define TXT_LINK_BYTES "Bytes in %lu, out %lu; frames in %lu, out %lu" /* max 38 */
#define TXT_LINK_ERRORS "Damaged %lu, stray bytes %lu, line errors %lu, overruns %lu" /* max 50 */
#define TXT_LINK_SESSIONS "Connected %lu times, lost %lu; messages in %lu, out %lu" /* max 47 */
#define TXT_LINK_BLOCKS "Blocks sent %lu, good %lu, bad %lu, lost %lu" /* max 44 */
#define TXT_LINK_HINT "Loopback: take the radio wires off, connect GP4 to GP5." /* max 58 */
/* TXT_ST_PASS or TXT_ST_FAIL, CHIP_ONLY, RESULT and 9 digits: 58 columns */
#define TXT_LINK_RESULT "%s%s: %lu good, %lu bad, %lu lost, %lu s" /* max 29 */
#define TXT_LINK_CHIP_ONLY " (chip only, no wire)"
#define TXT_LINK_NO_ECHO "Nothing came back: is GP4 connected to GP5?" /* max 58 */
#define TXT_LINK_STOPPED "Stopped." /* max 58 */

/* --------------------------------------- ui/page_link.c: 12 WIRING */
#define TXT_WIRE_TITLE "12 WIRING" /* max 20 */
/* from x=8 to the edge: 59 columns. The table keeps its columns: UART1 from
 * column 2, J2 at 28-31, ThinkNode from 40. */
#define TXT_WIRE_BOTH_OFF "Both boards off. Use UART1 or the J2 pins, not both:" /* max 59 */
#define TXT_WIRE_HEAD "  UART1, from the J14 edge   J2 pin    ThinkNode contact" /* max 59 */
#define TXT_WIRE_GND "  1st  GND ................. GND ...... 12  GND"
#define TXT_WIRE_3V3 "  2nd  3.3V ................ --- ...... leave it free!" /* max 59 */
#define TXT_WIRE_TX "  3rd  GP4 ---------------->  4  -----> 3   IO18"
#define TXT_WIRE_RX "  4th  GP5 <----------------  5  <----- 2   IO8"
#define TXT_WIRE_CONTACTS "ThinkNode contacts: top to bottom, battery on the left." /* max 59 */
#define TXT_WIRE_METER "Check the cable with a meter: colours can mislead." /* max 59 */
#define TXT_WIRE_NEVER "Never join 3V3, 5V or batteries. Antenna on before power." /* max 59 */
#define TXT_WIRE_ONCE "Once, over the ThinkNode's USB port (docs/WIRING.md):" /* max 59 */
#define TXT_WIRE_CMD "  make radio-setup PORT=/dev/cu...."
/* one sentence over three lines */
#define TXT_WIRE_REST1 "Everything else is set in 10 COMMUNICATOR. Then 11 RADIO" /* max 59 */
#define TXT_WIRE_REST2 "LINK shows READY. Close other programs that use the radio:" /* max 59 */
#define TXT_WIRE_REST3 "they would take its messages." /* max 59 */

/* ------------------------------------------------- ui/page_button.c */
#define TXT_MBTN_TITLE "6 BUTTONS" /* max 20 */
/* from x=8 to the edge: 59 columns */
#define TXT_MBTN_ABOUT "Each button connects its J2 contact to GND. Press them all." /* max 59 */
/* name of the third button, scale 2, 96 px; the others are A and B */
#define TXT_MBTN_MODE "MODE" /* max 5 */
/* 188 px: 23 columns; two numbers of up to 2 digits */
#define TXT_MBTN_PIN "GP%u, J2 contact %u" /* max 19 */
/* after the function in the games, TXT_GAME_F_* or TXT_KEYS_F_*, and a comma */
#define TXT_MBTN_USE_A "OK" /* max 12 */
#define TXT_MBTN_USE_B "back" /* max 12 */
#define TXT_MBTN_USE_MODE "CONFIG - CHAT - GAMES" /* max 23 */
/* 168 px: 21 columns */
#define TXT_MBTN_DOWN "PRESSED" /* max 21 */
#define TXT_MBTN_UP "released" /* max 21 */
#define TXT_MBTN_PRESSES "presses: %lu" /* max 15 */
/* 464 px: 58 columns */
#define TXT_MBTN_HELP "No reaction? Check the contact and the wire to GND." /* max 58 */
#define TXT_MBTN_STRAY "GP%d is at GND: a button on the wrong contact?" /* max 56 */
#define TXT_MBTN_FIRST "Press every button first." /* max 58 */
#define TXT_MBTN_PASSED "Noted in 9 RESULTS/EXPORT." /* max 58 */
/* buttons 232 px */
#define TXT_MBTN_ZERO "COUNT FROM 0" /* max 28 */
#define TXT_MBTN_OK "ALL THREE WORK" /* max 28 */
/* results page, reason column 224 px: 26 columns, three numbers of 3 digits */
#define TXT_MBTN_RESULT "A %lu, B %lu, MODE %lu" /* max 17 */

/* ------------------------------------------------- core/mtclient.c */
/* connection to the radio: "Radio: %s" and "Connection: %s" */
#define TXT_RADIO_ST_OFF "OFF" /* max 40 */
#define TXT_RADIO_ST_CONNECTING "CONNECTING" /* max 40 */
#define TXT_RADIO_ST_READING "READING SETTINGS" /* max 40 */
#define TXT_RADIO_ST_READY "READY" /* max 40 */
#define TXT_RADIO_ST_WRITING "WRITING SETTINGS" /* max 40 */
#define TXT_RADIO_ST_RESTARTING "RADIO RESTARTING" /* max 40 */
/* settings writer: status line of 10 COMMUNICATOR, 464 px */
#define TXT_RADIO_AP_RUNNING "writing settings to the radio..." /* max 58 */
#define TXT_RADIO_AP_OK "settings written and read back: OK" /* max 58 */
#define TXT_RADIO_AP_ALREADY "the radio already has these settings" /* max 58 */
#define TXT_RADIO_AP_VERIFY_FAILED "read back differs: settings NOT accepted" /* max 58 */
#define TXT_RADIO_AP_NO_ANSWER "the radio did not confirm the settings" /* max 58 */
#define TXT_RADIO_AP_MANAGED "refused: the radio is in managed mode" /* max 58 */
#define TXT_RADIO_AP_NOT_READY "the radio is not connected" /* max 58 */

/* ------------------------------------------------- core/settings.c */
/* region row: after the name (6) and 2 spaces, 46 columns in all */
#define TXT_RADIO_EU_868 "869.4-869.65 MHz, 10% airtime" /* max 38 */
#define TXT_RADIO_UA_868 "868.0-868.6 MHz, 1% airtime" /* max 38 */
#define TXT_RADIO_EU_433 "433-434 MHz, 10% airtime" /* max 38 */
#define TXT_RADIO_UA_433 "433-434.7 MHz, 10% airtime" /* max 38 */
#define TXT_RADIO_US "902-928 MHz" /* max 38 */
/* speed row: after the preset name and 2 spaces */
#define TXT_RADIO_LONG_FAST "default, about 1 kbit/s" /* max 35 */
#define TXT_RADIO_LONG_MODERATE "longer range, slower" /* max 31 */
#define TXT_RADIO_MEDIUM_FAST "shorter range, faster" /* max 33 */
#define TXT_RADIO_SHORT_FAST "short range, fast" /* max 34 */
/* a region or preset the table does not know */
#define TXT_RADIO_OTHER "other" /* max 10 */
#define TXT_RADIO_UNSET "UNSET" /* max 10 */

/* ------------------------------------------------------------ ui/mb.c */
/* mode tabs, 84 px: 10 columns */
#define TXT_MB_TAB_CONFIG "CONFIG" /* max 10 */
#define TXT_MB_TAB_CHAT "CHAT" /* max 10 */
#define TXT_MB_TAB_GAMES "GAMES" /* max 10 */
/* radio status at the right of the header, 212 px: "%lu NEW  " + radio +
 * two spaces + HH:MM, 26 columns with two digits */
#define TXT_MB_RADIO_OK "RADIO OK" /* max 9 */
#define TXT_MB_NO_RADIO "NO RADIO" /* max 9 */
#define TXT_MB_RADIO_WAIT "RADIO..." /* max 9 */
#define TXT_MB_NEW "%lu NEW  " /* max 8 */
/* notices over the header: 58 columns; a name (%s) takes up to 25 */
#define TXT_MB_INVITED "%s invites you to play: see GAMES" /* max 33 */
#define TXT_MB_ACCEPTED "%s accepted your invitation" /* max 33 */
#define TXT_MB_SEATED "Your seat is confirmed: GAMES" /* max 58 */
#define TXT_MB_STARTED "The game with %s is on: see GAMES" /* max 33 */
#define TXT_MB_MOVED "%s has moved: your turn" /* max 33 */
#define TXT_MB_GAME_OVER "Game: %s"
#define TXT_MB_NO_ANSWER "%s does not answer yet" /* max 33 */

/* ------------------------------------------------------ ui/page_chat.c */
#define TXT_CHAT_WRITE "WRITE A MESSAGE" /* max 22 */
#define TXT_CHAT_PEOPLE "PEOPLE" /* max 11 */
#define TXT_CHAT_END "END" /* max 4 */
/* first line of a message: "HH:MM me → name  " then the delivery mark, 53
 * columns; with a name of 10 the mark has 30, widest English 22 */
#define TXT_CHAT_ME_TO "me → %s  "
#define TXT_CHAT_ALL "all" /* max 25 */
#define TXT_CHAT_TO_ME " → me" /* max 7 */
#define TXT_CHAT_MESHTASTIC "  (Meshtastic)"
#define TXT_CHAT_WAITING "waiting" /* max 22 */
#define TXT_CHAT_WAITING_AIRTIME "waiting: airtime limit" /* max 22 */
#define TXT_CHAT_SENT "↑ sent" /* max 22 */
#define TXT_CHAT_AT_RADIO "✓ at the other radio" /* max 22 */
#define TXT_CHAT_ON_AIR "✓ on the air" /* max 22 */
#define TXT_CHAT_RECEIVED "✓✓ received" /* max 22 */
/* not delivered: after "✗ ", the radio's reason; the USB console keeps
 * mt_err_name() */
#define TXT_CHAT_ERR_OK "OK" /* max 21 */
#define TXT_CHAT_ERR_NO_ROUTE "no route" /* max 21 */
#define TXT_CHAT_ERR_REFUSED "refused" /* max 21 */
#define TXT_CHAT_ERR_TIMEOUT "timeout" /* max 21 */
#define TXT_CHAT_ERR_RADIO_OFF "radio off" /* max 21 */
#define TXT_CHAT_ERR_NOBODY "nobody answered" /* max 21 */
#define TXT_CHAT_ERR_CHANNEL "different channel key" /* max 21 */
#define TXT_CHAT_ERR_TOO_LONG "too long" /* max 21 */
#define TXT_CHAT_ERR_NO_RESPONSE "no response" /* max 21 */
#define TXT_CHAT_ERR_AIRTIME "airtime limit, wait" /* max 21 */
#define TXT_CHAT_ERR_NODE_KEY "node key unknown" /* max 21 */
#define TXT_CHAT_ERR_RADIO "radio error" /* max 21 */
/* empty chat: from x=6 to the arrows at x=438, 54 columns */
#define TXT_CHAT_NO_MESSAGES "No messages yet." /* max 54 */
#define TXT_CHAT_EMPTY_HINT "Write to everyone, or press PEOPLE to see who is near." /* max 54 */
#define TXT_CHAT_NO_RADIO_HINT "Connect the radio first: CONFIG, 10 COMMUNICATOR." /* max 54 */
/* recipient button, 180 px; the name is shortened to fit */
#define TXT_CHAT_TO "TO: %s" /* max 8 */
#define TXT_CHAT_QUEUE_FULL "Too many messages are waiting. Yours is kept: WRITE." /* max 58 */
/* text entry: hint 58 columns, OK key 72 px */
#define TXT_CHAT_HINT "Up to 70 Ukrainian or 140 Latin letters." /* max 58 */
#define TXT_CHAT_SEND "SEND" /* max 8 */
/* header after BACK, left of the radio status */
#define TXT_CHAT_WHO_TO "WHO TO WRITE TO" /* max 21 */

/* ---------------------------------------------------- ui/page_people.c */
/* buttons 180 px: 22 columns */
#define TXT_PPL_EVERYONE "EVERYONE" /* max 22 */
#define TXT_PPL_ASK "WHO IS HERE?" /* max 22 */
/* column heads: name from x=8, node at 192, heard and signal at 264 */
#define TXT_PPL_NAME "NAME" /* max 22 */
#define TXT_PPL_NODE "NODE" /* max 8 */
#define TXT_PPL_HEARD_SIGNAL "HEARD  SIGNAL" /* max 27 */
/* heard: 7 columns, then SNR and the kind of node, 27 columns in all */
#define TXT_PPL_NOW "now" /* max 7 */
#define TXT_PPL_MIN "%lu min" /* max 5 */
#define TXT_PPL_HOURS "%lu h" /* max 4 */
#define TXT_PPL_SIGNAL "%s%4d.%d dB %s" /* max 5 */
#define TXT_PPL_RELAYED "relayed" /* max 10 */
#define TXT_PPL_DIRECT "direct" /* max 10 */
#define TXT_PPL_NO_MESHBOY "no Meshboy" /* max 10 */
#define TXT_PPL_KNOWN "known to the radio" /* max 27 */
#define TXT_PPL_NOBODY "Nobody yet. Press WHO IS HERE? and wait a little." /* max 59 */
/* notices: 58 columns */
#define TXT_PPL_NOT_CONNECTED "The radio is not connected." /* max 58 */
#define TXT_PPL_ASKING "Asking. Answers come within 15 seconds." /* max 58 */
#define TXT_PPL_JUST_ASKED "Just asked. Wait 20 seconds before asking again." /* max 58 */

/* ------------------------------------------------------- ui/page_kbd.c */
/* function keys: SHIFT 56 px, language 64, SPACE 112, CLR 56, OK 72 */
#define TXT_KB_SHIFT_ON "⇧ON" /* max 6 */
#define TXT_KB_LAT "LAT" /* max 7 */
#define TXT_KB_SPACE "SPACE" /* max 13 */
#define TXT_KB_CLEAR "CLR" /* max 6 */
#define TXT_KB_OK "OK" /* max 8 */
/* under the text: 58 columns, two numbers of up to 3 digits */
#define TXT_KB_FULL "That is all that fits (%u of %u bytes)." /* max 52 */

/* ------------------------------------------------------ ui/page_menu.c */
/* tiles 154 px wide: 19 columns; the others are TXT_MENU_* of the
 * diagnostic firmware */
#define TXT_MBM_STATUS "1 STATUS" /* max 18 */
#define TXT_MBM_BUTTON "6 BUTTONS" /* max 18 */
#define TXT_MBM_COMM "10 COMMUNICATOR" /* max 18 */
#define TXT_MBM_LINK "11 RADIO LINK" /* max 18 */
#define TXT_MBM_WIRING "12 WIRING" /* max 18 */
/* status line of a tile: 142 px, 17 columns */
#define TXT_MBM_NICK_UNSET "choose a nickname" /* max 17 */
#define TXT_MBM_CONNECTED "CONNECTED" /* max 17 */
#define TXT_MBM_CONNECTING "CONNECTING" /* max 17 */
#define TXT_MBM_WIRING_HINT "how to connect" /* max 17 */
#define TXT_MBM_NOT_CAL "NOT CALIBRATED" /* max 17 */
#define TXT_MBM_NOT_RUN "tests not run" /* max 17 */
#define TXT_MBM_TOUCH_UNCAL "Touch is not calibrated: open 3 TOUCH" /* max 59 */

/* SIGNAL RUN texts are in crowpanel_diag/src/lang/en.h (TXT_GAME_). */

/* ---- ui/page_games.c */
/* descriptions: one line, 40 columns beside one button, 24 beside two */
#define TXT_GAMES_SR_ABOUT "Fly a drone in the caves. Needs AD KEY." /* max 40 */
#define TXT_GAMES_BB_ABOUT "Break all the bricks with the ball." /* max 40 */
#define TXT_GAMES_CK_ABOUT "International, 100 cells" /* max 24 */
#define TXT_GAMES_DT_ABOUT "Surround the other dots" /* max 24 */
/* buttons 126 px: 15 columns */
#define TXT_GAMES_PLAY "PLAY" /* max 15 */
#define TXT_GAMES_VS_PROGRAM "VS PROGRAM" /* max 15 */
#define TXT_GAMES_WITH_FRIEND "WITH A FRIEND" /* max 15 */
/* an invitation: 260 px (32 columns), %s is TXT_CK_NAME or TXT_DT_NAME; buttons 96 px */
#define TXT_GAMES_INVITES_ALL "invites everyone: %s" /* max 20 */
#define TXT_GAMES_INVITES_YOU "invites you: %s" /* max 20 */
#define TXT_GAMES_ACCEPT "ACCEPT" /* max 11 */
#define TXT_GAMES_REFUSE "REFUSE" /* max 11 */
/* lines across the screen from x = 8 */
/* these two end before the button at x = 344, 126 px wide */
#define TXT_GAMES_INVITATIONS "INVITATIONS" /* max 41 */
#define TXT_GAMES_NO_INVITATIONS "Invitations from friends appear here." /* max 41 */
#define TXT_GAMES_KEYS "KEY SETUP" /* max 15 */
#define TXT_GAMES_OWN_OPEN "Your own invitation is open: WITH A FRIEND shows it." /* max 58 */
/* choosing a friend (page_people.c): header title, button 180 px */
#define TXT_GAMES_WHO "WHO TO PLAY WITH" /* max 21 */
#define TXT_GAMES_INVITE_ALL "INVITE EVERYONE" /* max 22 */
/* notices over the header: 464 px */
#define TXT_GAMES_SEND_FAILED "Could not send: too many messages are waiting." /* max 58 */
#define TXT_GAMES_FINISH_FIRST "Finish your current game first." /* max 58 */

/* ---- ui/page_keys.c */
/* header after BACK; the line under it: 58 columns */
#define TXT_KEYS_TITLE "KEY SETUP" /* max 21 */
#define TXT_KEYS_ABOUT "AD keys K1-K5 and the buttons A and B, for all games." /* max 58 */
/* functions: 76 px; UP, DOWN, FIRE and BOMB are TXT_GAME_F_* */
#define TXT_KEYS_F_LEFT "LEFT" /* max 9 */
#define TXT_KEYS_F_RIGHT "RIGHT" /* max 9 */
#define TXT_KEYS_F_ENTER "ENTER" /* max 9 */
/* what the function also does: 174 px before the CHANGE button */
#define TXT_KEYS_H_LEFT "in SIGNAL RUN: BOMB" /* max 21 */
#define TXT_KEYS_H_RIGHT "in SIGNAL RUN: FIRE" /* max 21 */
#define TXT_KEYS_H_ENTER "in SIGNAL RUN: PAUSE" /* max 21 */
#define TXT_KEYS_H_FIRE "other games: ENTER" /* max 21 */
#define TXT_KEYS_H_BOMB "other games: BACK" /* max 21 */
#define TXT_KEYS_WAIT "press a key or button..." /* max 29 */
/* message line: 464 px (58 columns); %s is a function, then its number of 7 */
#define TXT_KEYS_ASK "Press a key or button for %s" /* max 49 */
#define TXT_KEYS_ASK_ALL "Press a key or button for %s (%d/%d), or SAVE" /* max 46 */
#define TXT_KEYS_DONE "All assigned. SAVE to keep, CANCEL to discard." /* max 58 */
#define TXT_KEYS_DEFAULTS "Default keys. SAVE to keep, CANCEL to discard." /* max 58 */
#define TXT_KEYS_NOT_CAL "AD KEY is not calibrated: only A and B work here." /* max 58 */

/* ---- ui/page_checkers.c */
/* name: header (94..192) and games menu (24 columns) */
#define TXT_CK_NAME "CHECKERS 100" /* max 12 */
/* button in the header, 66 px: how the board or the paper looks now */
#define TXT_CK_BOARD_LIGHT "LIGHT" /* max 7 */
#define TXT_CK_BOARD_DARK "DARK" /* max 7 */
/* notice over the header; %s is persist_status_text() */
#define TXT_CK_BOARD_NOT_SAVED "Board colours NOT saved (%s): until restart" /* max 42 */
/* side panel: lines word-wrapped to 23 columns, at most 3 lines each */
#define TXT_CK_WITH_PROGRAM "With the program" /* wrap */
#define TXT_CK_YOU_WHITE "You play WHITE" /* wrap */
#define TXT_CK_YOU_BLACK "You play BLACK" /* wrap */
#define TXT_CK_YOUR_TURN "Your turn" /* wrap */
#define TXT_CK_MUST_CAPTURE "Your turn: you must capture" /* wrap */
#define TXT_CK_THINKING "Thinking..." /* wrap */
#define TXT_CK_COUNTS "White %d, black %d" /* wrap */
#define TXT_CK_LAST "Last: %d%c%d" /* wrap */
#define TXT_CK_YOU_WIN "YOU WIN!" /* wrap */
#define TXT_CK_YOU_LOSE "You lose." /* wrap */
/* the console keeps ck_result_name() */
#define TXT_CK_DRAW "DRAW" /* wrap */
#define TXT_CK_DRAW_REPEAT "DRAW: position repeated" /* wrap */
#define TXT_CK_DRAW_25 "DRAW: 25 king moves" /* wrap */
#define TXT_CK_DRAW_16 "DRAW: 16-move ending" /* wrap */
#define TXT_CK_DRAW_5 "DRAW: 5-move ending" /* wrap */
#define TXT_CK_WITH "With %s" /* wrap */
#define TXT_CK_WITH_ALL "With everyone" /* wrap */
#define TXT_CK_INVITED "Invitation sent. Waiting for an answer, up to 3 minutes." /* wrap */
#define TXT_CK_SEATING "Asking for the seat..." /* wrap */
#define TXT_CK_CHOOSE "Choose your colour. You go first." /* wrap */
#define TXT_CK_ACCEPTED "Accepted! Your friend chooses the colour and goes first." /* wrap */
#define TXT_CK_NO_ANSWER "No answer. Press SYNC to try again." /* wrap */
#define TXT_CK_SENDING_AGAIN "Sending again..." /* wrap */
#define TXT_CK_SENDING "Sending your move..." /* wrap */
#define TXT_CK_WAITING "Waiting for the other move" /* wrap */
#define TXT_CK_ASK_GIVE_UP "Give up the game?" /* wrap */
#define TXT_CK_WIN_GAVE_UP "YOU WIN! Your friend gave up." /* wrap */
#define TXT_CK_GAVE_UP "You gave up." /* wrap */
#define TXT_CK_GAME_OVER "Game over: %s." /* wrap */
/* side panel buttons 186 px: 23 columns */
#define TXT_CK_LEVEL_EASY "LEVEL: EASY" /* max 23 */
#define TXT_CK_LEVEL_MEDIUM "LEVEL: MEDIUM" /* max 23 */
#define TXT_CK_LEVEL_HARD "LEVEL: HARD" /* max 23 */
#define TXT_CK_PLAY_WHITE "PLAY: WHITE" /* max 23 */
#define TXT_CK_PLAY_BLACK "PLAY: BLACK" /* max 23 */
#define TXT_CK_NEW_GAME "NEW GAME" /* max 23 */
#define TXT_CK_WHITE "WHITE" /* max 23 */
#define TXT_CK_BLACK "BLACK" /* max 23 */
#define TXT_CK_CANCEL "CANCEL" /* max 23 */
#define TXT_CK_SYNC "SYNC" /* max 23 */
#define TXT_CK_GIVE_UP "GIVE UP" /* max 23 */
#define TXT_CK_YES_GIVE_UP "YES, GIVE UP" /* max 23 */
#define TXT_CK_NO_PLAY_ON "NO, PLAY ON" /* max 23 */
#define TXT_CK_PLAY_AGAIN "PLAY AGAIN" /* max 23 */
#define TXT_CK_CLOSE "CLOSE" /* max 23 */
/* notices over the header: 464 px */
#define TXT_CK_NEXT_GAME "From the next game on." /* max 58 */
#define TXT_CK_ASKING "Asking the other device..." /* max 58 */
#define TXT_CK_INVITE_FAILED "Could not send the invitation." /* max 58 */
/* why a paired game ended: mb_reason_text(), after "Game over: " in the panel
 * and in a notice (mb.c); the console keeps mbp_reason_name() */
#define TXT_CK_R_DECLINED "declined" /* max 36 */
#define TXT_CK_R_BUSY "busy with another game" /* max 36 */
#define TXT_CK_R_TAKEN "someone else was faster" /* max 36 */
#define TXT_CK_R_UNSUPPORTED "does not have this game" /* max 36 */
#define TXT_CK_R_CANCELLED "invitation withdrawn" /* max 36 */
#define TXT_CK_R_RESIGN "resigned" /* max 36 */
#define TXT_CK_R_FINISHED "game finished" /* max 36 */
#define TXT_CK_R_DRAW "draw" /* max 36 */
#define TXT_CK_R_TIMEOUT "no answer" /* max 36 */
#define TXT_CK_R_DESYNC "boards differ" /* max 36 */
#define TXT_CK_R_NO_SESSION "game was lost after a restart" /* max 36 */
#define TXT_CK_R_CLOSED "closed" /* max 36 */

/* ---- ui/page_dots.c; it also uses texts of page_checkers.c (TXT_CK_) */
/* name: header (94..192) and games menu (24 columns) */
#define TXT_DT_NAME "DOTS" /* max 12 */
/* side panel: lines word-wrapped to 23 columns, at most 3 lines each */
#define TXT_DT_YOU_RED "You play RED" /* wrap */
#define TXT_DT_YOU_BLUE "You play BLUE" /* wrap */
#define TXT_DT_YOUR_TURN "Your turn: tap a point twice" /* wrap */
#define TXT_DT_PASSED "Your opponent passed. PASS ends the game." /* wrap */
#define TXT_DT_SCORE "Red %d, blue %d" /* wrap */
/* buttons 186 px: 23 columns */
#define TXT_DT_PLAY_RED "PLAY: RED" /* max 23 */
#define TXT_DT_PLAY_BLUE "PLAY: BLUE" /* max 23 */
#define TXT_DT_RED "RED" /* max 23 */
#define TXT_DT_BLUE "BLUE" /* max 23 */
#define TXT_DT_PASS "PASS" /* max 23 */

/* ---- ui/page_bricks.c; it also uses texts of SIGNAL RUN (TXT_GAME_) */
/* name: header (94..240), games menu, and scale 3 on the title before the mascot */
#define TXT_BB_NAME "BRICK BREAKER" /* max 13 */
/* title: x = 16 to the mascot at x = 340 */
#define TXT_BB_ABOUT1 "Break all the bricks with the ball." /* max 40 */
#define TXT_BB_ABOUT2 "Catch what falls out of them:" /* max 40 */
/* the two bonuses, after their pictures: x = 60 to the mascot */
#define TXT_BB_MULTI "two more balls" /* max 34 */
#define TXT_BB_WIDE "a wide platform for 15 seconds" /* max 34 */
/* instead of the keys, 316 px: the game can be played by touch */
#define TXT_BB_NO_KEYS "For the keys, calibrate 7 AD KEY." /* max 39 */
/* before the keys that do it */
#define TXT_BB_LAUNCH "LAUNCH" /* max 9 */
/* below the mascot: the whole width */
#define TXT_BB_TOUCH1 "Touch: drag the platform, let go to launch the ball." /* max 57 */
#define TXT_BB_TOUCH2 "A tap on the score at the top pauses." /* max 57 */
/* in the middle of the screen; %s is a key label (up to 6 letters) */
#define TXT_BB_READY "Touch and let go, or press %s: the ball starts" /* max 52 */
/* second line of the box, 37 columns */
#define TXT_BB_PAUSED_HINT "tap or %s: go on, BACK: quit" /* max 31 */
#define TXT_BB_CLEARED "all bricks broken  +%d" /* max 32 */
#define TXT_BB_OVER_HINT "score %06lu - again: tap or %s" /* max 25 */
#endif
