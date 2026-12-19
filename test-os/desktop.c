#include <stdint.h>
#include <nuvex/boot_info.h>
#include <nuvex/keyboard.h>
#include <nuvex/console.h>
#include <nuvex/shell.h>
#include "desktop.h"

static volatile uint32_t *g_framebuffer;
static uint64_t g_width;
static uint64_t g_height;
static uint64_t g_pitch;
static uint32_t g_pixel_format;

static const uint8_t g_font[36][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17},
    {14,4,4,4,4,4,14}, {7,2,2,2,18,18,12},
    {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17},
    {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4},
    {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14}
};

static uint32_t encode_color(uint32_t value)
{
    if (g_pixel_format == 0U) {
        return ((value & 0x000000FFU) << 16U) |
               (value & 0x0000FF00U) |
               ((value & 0x00FF0000U) >> 16U);
    }
    return value;
}

static void fill_rect(uint64_t x, uint64_t y, uint64_t width, uint64_t height, uint32_t value)
{
    if (x >= g_width || y >= g_height) {
        return;
    }
    if (width > g_width - x) {
        width = g_width - x;
    }
    if (height > g_height - y) {
        height = g_height - y;
    }

    uint32_t pixel = encode_color(value);
    for (uint64_t row = 0; row < height; ++row) {
        volatile uint32_t *line = g_framebuffer + ((y + row) * (g_pitch / 4U)) + x;
        for (uint64_t column = 0; column < width; ++column) {
            line[column] = pixel;
        }
    }
}

static void get_glyph(char character, uint8_t rows[7])
{
    for (uint32_t row = 0; row < 7; ++row) {
        rows[row] = 0;
    }

    if (character >= 'a' && character <= 'z') {
        character = (char)(character - 'a' + 'A');
    }

    if (character >= 'A' && character <= 'Z') {
        for (uint32_t row = 0; row < 7; ++row) {
            rows[row] = g_font[(uint32_t)(character - 'A')][row];
        }
    } else if (character >= '0' && character <= '9') {
        for (uint32_t row = 0; row < 7; ++row) {
            rows[row] = g_font[26U + (uint32_t)(character - '0')][row];
        }
    } else if (character == '.') {
        rows[6] = 4;
    } else if (character == ':') {
        rows[2] = 4;
        rows[5] = 4;
    } else if (character == '-') {
        rows[3] = 31;
    }
}

static void draw_text(const char *value, uint64_t x, uint64_t y, uint32_t foreground, uint32_t scale)
{
    uint64_t start_x = x;
    uint64_t advance = 6U * scale;
    uint64_t line_height = 10U * scale;

    while (*value != '\0' && y + 7U * scale < g_height) {
        if (*value == '\n' || x + 5U * scale >= g_width) {
            x = start_x;
            y += line_height;
            if (*value == '\n') {
                ++value;
                continue;
            }
        }

        if (*value == ' ') {
            x += advance;
            ++value;
            continue;
        }

        uint8_t rows[7];
        get_glyph(*value++, rows);
        for (uint32_t row = 0; row < 7; ++row) {
            for (uint32_t column = 0; column < 5; ++column) {
                if ((rows[row] & (1U << (4U - column))) != 0U) {
                    fill_rect(x + column * scale, y + row * scale, scale, scale, foreground);
                }
            }
        }
        x += advance;
    }
}

static void draw_desktop_icon(uint64_t x, uint64_t y, uint32_t accent, const char *label)
{
    fill_rect(x, y, 54, 54, 0x002B3B57U);
    fill_rect(x + 7U, y + 7U, 40, 40, accent);
    fill_rect(x + 13U, y + 14U, 28, 4, 0x00F4F7FCU);
    fill_rect(x + 13U, y + 23U, 28, 4, 0x00F4F7FCU);
    fill_rect(x + 13U, y + 32U, 19, 4, 0x00F4F7FCU);
    draw_text(label, x - 5U, y + 62U, 0x00F4F7FCU, 1U);
}

int nuvex_testos_draw_desktop(const nuvex_boot_info_t *boot_info)
{
    if (boot_info == 0 ||
        boot_info->framebuffer_address == 0 ||
        boot_info->framebuffer_width < 640U ||
        boot_info->framebuffer_height < 400U ||
        boot_info->framebuffer_pitch < boot_info->framebuffer_width * 4U ||
        boot_info->framebuffer_pixel_format > 1U ||
        boot_info->framebuffer_height > UINT64_MAX / boot_info->framebuffer_pitch ||
        boot_info->framebuffer_pitch * boot_info->framebuffer_height > boot_info->framebuffer_size) {
        return 0;
    }

    g_framebuffer = (volatile uint32_t *)(uintptr_t)boot_info->framebuffer_address;
    g_width = boot_info->framebuffer_width;
    g_height = boot_info->framebuffer_height;
    g_pitch = boot_info->framebuffer_pitch;
    g_pixel_format = boot_info->framebuffer_pixel_format;

    fill_rect(0, 0, g_width, g_height, 0x00101B32U);

    for (uint64_t y = 42U; y < g_height - 82U; ++y) {
        uint32_t shade = (uint32_t)((y * 14U) / g_height);
        fill_rect(0, y, g_width, 1U, 0x00101B32U + (shade << 8U));
    }

    fill_rect(0, 0, g_width, 42U, 0x00192338U);
    fill_rect(0, 41U, g_width, 1U, 0x00394A63U);
    draw_text("NUVEX", 24U, 15U, 0x00FFFFFFU, 1U);
    draw_text("TEST OS", 82U, 15U, 0x008EA7C7U, 1U);
    draw_text("DESKTOP PREVIEW", g_width / 2U - 70U, 15U, 0x00AAB7CAU, 1U);

    draw_desktop_icon(34U, 76U, 0x004C91D8U, "SYSTEM");
    draw_desktop_icon(34U, 166U, 0x0057B99AU, "ABOUT");

    uint64_t panel_width = g_width > 1000U ? 700U : g_width - 160U;
    uint64_t panel_height = g_height > 650U ? 330U : 250U;
    uint64_t panel_x = (g_width - panel_width) / 2U;
    uint64_t panel_y = (g_height - panel_height) / 2U - 12U;

    fill_rect(panel_x + 8U, panel_y + 10U, panel_width, panel_height, 0x00091220U);
    fill_rect(panel_x, panel_y, panel_width, panel_height, 0x00192338U);
    fill_rect(panel_x, panel_y, panel_width, 38U, 0x00253650U);
    fill_rect(panel_x, panel_y, 4U, panel_height, 0x004C91D8U);
    fill_rect(panel_x + 18U, panel_y + 15U, 9U, 9U, 0x004C91D8U);
    draw_text("WELCOME TO NUVEX", panel_x + 42U, panel_y + 14U, 0x00FFFFFFU, 1U);

    draw_text("NUVEX TEST OS", panel_x + 34U, panel_y + 78U, 0x00FFFFFFU, 3U);
    draw_text("A SIMPLE DESKTOP BUILT ON NUVEX KERNEL", panel_x + 36U, panel_y + 126U, 0x008EA7C7U, 1U);
    fill_rect(panel_x + 34U, panel_y + 160U, panel_width - 68U, 1U, 0x00394A63U);
    draw_text("KERNEL VERSION 0.5.0", panel_x + 36U, panel_y + 184U, 0x00D5E2F2U, 1U);
    draw_text("BOOTED THROUGH UEFI", panel_x + 36U, panel_y + 210U, 0x00D5E2F2U, 1U);
    draw_text("DESKTOP ONLY - NO APPS OR SHELL", panel_x + 36U, panel_y + 236U, 0x008EA7C7U, 1U);

    fill_rect(0, g_height - 82U, g_width, 82U, 0x00192338U);
    fill_rect(0, g_height - 82U, g_width, 1U, 0x00394A63U);
    uint64_t dock_x = g_width / 2U - 100U;
    fill_rect(dock_x, g_height - 66U, 44U, 44U, 0x002B3B57U);
    fill_rect(dock_x + 9U, g_height - 55U, 26U, 22U, 0x004C91D8U);
    fill_rect(dock_x + 58U, g_height - 66U, 44U, 44U, 0x002B3B57U);
    fill_rect(dock_x + 68U, g_height - 55U, 24U, 22U, 0x0057B99AU);
    fill_rect(dock_x + 116U, g_height - 66U, 44U, 44U, 0x002B3B57U);
    fill_rect(dock_x + 127U, g_height - 55U, 22U, 22U, 0x00D5A85BU);
    draw_text("NUVEX TEST OS", 18U, g_height - 25U, 0x008EA7C7U, 1U);

    return 1;
}

void nuvex_testos_desktop_loop(const nuvex_boot_info_t *boot_info)
{
    for (;;) {
        int key = nuvex_keyboard_read_char();
        if (key < 0) {
            __asm__ volatile ("hlt" ::: "memory");
            continue;
        }
        if (key == 't' || key == 'T') {
            if (nuvex_console_initialize(boot_info)) {
                nuvex_shell_run();
                nuvex_console_deactivate();
            }
            (void)nuvex_testos_draw_desktop(boot_info);
        }
    }
}