#ifndef NUVEX_KEYBOARD_H
#define NUVEX_KEYBOARD_H
#include <stdint.h>
void nuvex_keyboard_initialize(void);
void nuvex_keyboard_handle_irq(void);
int nuvex_keyboard_read_scancode(uint8_t *scancode);
int nuvex_keyboard_read_char(void);
#endif
