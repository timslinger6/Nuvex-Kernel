#include <stdint.h>
#include <nuvex/panic.h>
#include <nuvex/serial.h>

static volatile uint32_t *framebuffer;
static uint64_t screen_width;
static uint64_t screen_height;
static uint64_t screen_pitch;
static uint64_t framebuffer_size;
static uint32_t framebuffer_pixel_format;

static const uint8_t font[36][7] = {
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

static uint32_t encode_color(uint32_t color)
{
    if (framebuffer_pixel_format == 0U)
        return ((color & 0x000000FFU) << 16U) | (color & 0x0000FF00U) | ((color & 0x00FF0000U) >> 16U);
    return color;
}

static void fill_rect(uint64_t x, uint64_t y, uint64_t width, uint64_t height, uint32_t color)
{
    if (framebuffer == 0 || x >= screen_width || y >= screen_height) return;

    if (width > screen_width - x) width = screen_width - x;
    if (height > screen_height - y) height = screen_height - y;

    for (uint64_t row = 0; row < height; ++row) {
        volatile uint32_t *line = framebuffer + ((y + row) * (screen_pitch / 4U)) + x;
        for (uint64_t col = 0; col < width; ++col) line[col] = encode_color(color);
    }
}

static void draw_glyph(uint8_t rows[7], uint32_t character)
{
    for (uint32_t row = 0; row < 7; ++row) rows[row] = 0;

    if (character >= 'A' && character <= 'Z') {
        for (uint32_t row = 0; row < 7; ++row)
            rows[row] = font[character - 'A'][row];
    } else if (character >= '0' && character <= '9') {
        for (uint32_t row = 0; row < 7; ++row)
            rows[row] = font[26U + character - '0'][row];
    } else {
        switch (character) {
            case '!': { const uint8_t g[7] = {4,4,4,4,4,0,4}; for (uint32_t i=0;i<7;++i) rows[i]=g[i]; break; }
            case '?': { const uint8_t g[7] = {14,17,1,2,4,0,4}; for (uint32_t i=0;i<7;++i) rows[i]=g[i]; break; }
            case '_': { rows[6] = 31; break; }
            case '(': { const uint8_t g[7] = {2,4,8,8,8,4,2}; for (uint32_t i=0;i<7;++i) rows[i]=g[i]; break; }
            case ')': { const uint8_t g[7] = {8,4,2,2,2,4,8}; for (uint32_t i=0;i<7;++i) rows[i]=g[i]; break; }
            case ',': { rows[5]=4; rows[6]=8; break; }
            case '=': { rows[2]=31; rows[4]=31; break; }
            case '+': { rows[1]=4; rows[2]=4; rows[3]=31; rows[4]=4; rows[5]=4; break; }
            case '#': { const uint8_t g[7] = {10,31,10,10,31,10,0}; for (uint32_t i=0;i<7;++i) rows[i]=g[i]; break; }
            case ':': { rows[2]=4; rows[5]=4; break; }
            case '.': { rows[6]=4; break; }
            case '-': { rows[3]=31; break; }
            case '/': { const uint8_t g[7] = {1,2,2,4,8,8,16}; for (uint32_t i=0;i<7;++i) rows[i]=g[i]; break; }
            default: break;
        }
    }
}

static void draw_char(char character, uint64_t x, uint64_t y, uint32_t color, uint32_t scale)
{
    if (character >= 'a' && character <= 'z') character = (char)(character - 'a' + 'A');
    uint8_t glyph[7];
    draw_glyph(glyph, (uint32_t)(uint8_t)character);

    for (uint32_t row = 0; row < 7; ++row) {
        for (uint32_t col = 0; col < 5; ++col) {
            if ((glyph[row] & (1U << (4U - col))) != 0U)
                fill_rect(x + col * scale, y + row * scale, scale, scale, color);
        }
    }
}

static void draw_text(const char *text, uint64_t x, uint64_t y, uint32_t color, uint32_t scale)
{
    const uint64_t start_x = x;
    const uint64_t advance = 6U * scale;
    const uint64_t line_height = 10U * scale;

    while (*text != '\0' && y < screen_height) {
        if (*text == '\n' || x > screen_width || advance > screen_width - x) {
            x = start_x;
            if (line_height > screen_height - y) return;
            y += line_height;
            if (*text == '\n') { ++text; continue; }
        }

        if (*text == ' ') {
            x += advance;
            ++text;
            continue;
        }

        draw_char(*text++, x, y, color, scale);
        x += advance;
    }
}

static void draw_warning_icon(uint64_t x, uint64_t y, uint64_t size)
{
    const uint32_t red = 0x00F05A67U;
    const uint32_t dark = 0x00192338U;
    for (uint64_t row = 0; row < size; ++row) {
        uint64_t half = (row * size) / (2U * size);
        uint64_t left = (size / 2U) - half;
        uint64_t right = (size / 2U) + half;
        fill_rect(x + left, y + row, right - left + 1U, 2, red);
    }
    fill_rect(x + size / 2U - 2U, y + size / 4U, 4, size / 3U, dark);
    fill_rect(x + size / 2U - 2U, y + (size * 3U) / 4U, 4, 4, dark);
}

void nuvex_panic_set_framebuffer(uint64_t address, uint64_t size, uint64_t width, uint64_t height, uint64_t pitch, uint32_t pixel_format)
{
    framebuffer = (volatile uint32_t *)(uintptr_t)address;
    framebuffer_size = size;
    screen_width = width;
    screen_height = height;
    screen_pitch = pitch;
    framebuffer_pixel_format = pixel_format;
}

static void render_panic_screen(const char *reason)
{
    if (framebuffer == 0 || screen_width < 320 || screen_height < 200 ||
        screen_width > UINT64_MAX / 4U || screen_pitch < screen_width * 4U ||
        (screen_pitch & 3U) != 0U || framebuffer_pixel_format > 1U ||
        screen_height > UINT64_MAX / screen_pitch ||
        screen_pitch * screen_height > framebuffer_size) return;

    const uint32_t background = 0x00101828U;
    const uint32_t panel = 0x00192338U;
    const uint32_t white = 0x00F4F7FCU;
    const uint32_t muted = 0x00AAB7CAU;
    const uint32_t red = 0x00F05A67U;
    const uint64_t margin = screen_width > 700 ? 64 : 24;
    const uint64_t panel_width = screen_width - margin * 2U;
    const uint64_t panel_height = screen_height > 500 ? screen_height - 128 : screen_height - 48;

    fill_rect(0, 0, screen_width, screen_height, background);
    fill_rect(0, 0, screen_width, 10, red);
    fill_rect(margin, 24, panel_width, panel_height, panel);
    fill_rect(margin, 24, 7, panel_height, red);

    draw_warning_icon(margin + 28, 54, 42);
    draw_text("NUVEX KERNEL PANIC", margin + 92, 62, white, screen_width > 800 ? 3 : 2);
    draw_text("A FATAL KERNEL ERROR OCCURRED", margin + 30, 132, red, 2);

    fill_rect(margin + 30, 166, panel_width - 60, 2, 0x00394A63U);
    draw_text("ERROR DETAILS", margin + 30, 190, muted, 1);
    draw_text(reason != 0 ? reason : "UNKNOWN ERROR", margin + 30, 220, white, 2);

    fill_rect(margin + 30, panel_height + 2, panel_width - 60, 2, 0x00394A63U);
    draw_text("SYSTEM HALTED", margin + 30, screen_height - 74, red, 2);
    draw_text("A restart is required.", margin + 30, screen_height - 44, muted, 1);
}

_Noreturn void nuvex_panic(const char *reason)
{
    __asm__ volatile ("cli" ::: "memory");

    nuvex_serial_write("\n========================================\n");
    nuvex_serial_write("          NUVEX KERNEL PANIC            \n");
    nuvex_serial_write("========================================\nREASON: ");
    nuvex_serial_write(reason != 0 ? reason : "unknown error");
    nuvex_serial_write("\nSYSTEM HALTED\n");

    render_panic_screen(reason);

    for (;;) __asm__ volatile ("hlt" ::: "memory");
}
