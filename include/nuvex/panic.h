#ifndef NUVEX_PANIC_H
#define NUVEX_PANIC_H
#include <stdint.h>
void nuvex_panic_set_framebuffer(uint64_t address, uint64_t size, uint64_t width, uint64_t height, uint64_t pitch, uint32_t pixel_format);
_Noreturn void nuvex_panic(const char *reason);
#endif
