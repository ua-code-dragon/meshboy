#include "testfw.h"
int g_fail = 0, g_checks = 0;
void suite_crc_utf8(void);
void suite_stats(void);
void suite_adkey(void);
void suite_touchcal(void);
void suite_sdcheck(void);
void suite_debounce(void);
void suite_img(void);
void suite_game(void);
void suite_gamekeys(void);
int main(void)
{
    suite_crc_utf8();
    suite_stats();
    suite_adkey();
    suite_touchcal();
    suite_sdcheck();
    suite_debounce();
    suite_img();
    suite_game();
    suite_gamekeys();
    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
