#ifndef BUTTONS_H
#define BUTTONS_H
/* The three buttons A, B and MODE (pins: config.h). Each closes its pin to GND;
 * the internal pull-up holds it high. The pins are only read, never driven.
 * A timer reads them every 5 ms, so a press during a long redraw is not lost. */
#include <stdbool.h>
#include <stdint.h>

typedef enum { BTN_A = 0, BTN_B, BTN_MODE, BTN_COUNT } btn_id_t;

void buttons_init(void);
bool button_down(btn_id_t b);          /* debounced */
uint32_t button_presses(btn_id_t b);   /* since the start, never cleared */
uint8_t button_pin(btn_id_t b);
const char *button_name(btn_id_t b);   /* A, B, MODE: USB console */
/* Bench test over USB: a press of 120 ms, through the same debouncer */
void button_simulate(btn_id_t b);

/* What is connected to another free pin; finds a wire on the wrong contact.
 * Reads it with the pull-up and then the pull-down, takes 0.1 ms. */
typedef enum { PIN_OPEN = 0, PIN_GND, PIN_3V3 } pin_wire_t;
pin_wire_t pin_probe(uint8_t gpio);
#endif
