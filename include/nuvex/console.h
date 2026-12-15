#ifndef NUVEX_CONSOLE_H
#define NUVEX_CONSOLE_H
#include <stdint.h>
#include <nuvex/boot_info.h>
int nuvex_console_initialize(const nuvex_boot_info_t *boot_info);
int nuvex_console_is_active(void);
void nuvex_console_deactivate(void);
void nuvex_console_clear(void);
void nuvex_console_write_char(char character);
void nuvex_console_scroll(int32_t lines);
#endif
