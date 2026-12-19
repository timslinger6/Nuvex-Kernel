#ifndef NUVEX_BOOT_INFO_H
#define NUVEX_BOOT_INFO_H

#include <stdint.h>

#define NUVEX_BOOT_INFO_MAGIC UINT64_C(0x4E55564558424F4F)
#define NUVEX_BOOT_MODE_UEFI 1U
#define NUVEX_BOOT_MODE_BIOS 2U
#define NUVEX_DEBUG_NORMAL 1U
#define NUVEX_DEBUG_PANIC 2U
#define NUVEX_DEBUG_PANIC_LONG 3U
#define NUVEX_DEBUG_SERIAL 4U
#define NUVEX_DEBUG_FRAMEBUFFER 5U
#define NUVEX_DEBUG_MEMORY_MAP 6U
#define NUVEX_DEBUG_HALT 7U
#define NUVEX_DEBUG_EXCEPTION 8U
#define NUVEX_DEBUG_INTERRUPTS 9U

typedef struct nuvex_boot_info {
    uint64_t magic;
    uint64_t memory_map_address;
    uint64_t memory_map_size;
    uint64_t memory_map_descriptor_size;
    uint64_t framebuffer_address;
    uint64_t framebuffer_size;
    uint64_t framebuffer_width;
    uint64_t framebuffer_height;
    uint64_t framebuffer_pitch;
    uint32_t framebuffer_pixel_format;
    uint32_t debug_action;
    uint32_t boot_mode;
    uint32_t reserved;
} nuvex_boot_info_t;

#endif
