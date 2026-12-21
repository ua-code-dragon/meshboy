#ifndef BOOT_TRACE_H
#define BOOT_TRACE_H
/*
 * Boot progress on the diagnostics UART (UART0 GP0/GP1 -> CH340 on USB-C
 * J15), written directly to the UART from the first line of main(), before
 * USB or the display exist. If a boot stalls, the last "[boot] <stage>" line
 * on J15 shows where. The first line also records the reset registers
 * (CHIP_RESET, watchdog REASON, scratch4) to tell power-on, RESET button and
 * bootrom reboots (after a UF2 copy) apart. Costs ~10 ms per boot.
 */
void boot_trace_init(void);
void boot_trace(const char *stage);
#endif
