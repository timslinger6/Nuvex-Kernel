#ifndef NUVEX_KEYBOARD_H
#define NUVEX_KEYBOARD_H
#include <stdint.h>
#define NUVEX_KEY_PAGE_UP 0x100
#define NUVEX_KEY_PAGE_DOWN 0x101
void nuvex_keyboard_initialize(void);
void nuvex_keyboard_handle_irq(void);
int nuvex_keyboard_read_scancode(uint8_t *scancode);
int nuvex_keyboard_read_char(void);
#endif
