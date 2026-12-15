#ifndef NUVEX_TEST_OS_DESKTOP_H
#define NUVEX_TEST_OS_DESKTOP_H

#include <nuvex/boot_info.h>

int nuvex_testos_draw_desktop(const nuvex_boot_info_t *boot_info);
void nuvex_testos_desktop_loop(const nuvex_boot_info_t *boot_info);

#endif
