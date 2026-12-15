#include <stdint.h>
#include <nuvex/serial.h>
#include <nuvex/console.h>
#include <nuvex/keyboard.h>

#define COM1_PORT 0x3F8U
#define COM1_LINE_STATUS (COM1_PORT + 5U)

static inline void nuvex_outb(uint16_t port,uint8_t value)
{
    __asm__ volatile("outb %0, %1"::"a"(value),"Nd"(port));
}

static inline uint8_t nuvex_inb(uint16_t port)
{
    uint8_t value;
    __asm__ volatile("inb %1, %0":"=a"(value):"Nd"(port));
    return value;
}

void nuvex_serial_initialize(void)
{
    nuvex_outb(COM1_PORT+1U,0x00U);
    nuvex_outb(COM1_PORT+3U,0x80U);
    nuvex_outb(COM1_PORT+0U,0x03U);
    nuvex_outb(COM1_PORT+1U,0x00U);
    nuvex_outb(COM1_PORT+3U,0x03U);
    nuvex_outb(COM1_PORT+2U,0xC7U);
    nuvex_outb(COM1_PORT+4U,0x0BU);
}

void nuvex_serial_write_char(char character)
{
    while ((nuvex_inb(COM1_LINE_STATUS)&0x20U)==0U)
        __asm__ volatile("pause");
    nuvex_outb(COM1_PORT,(uint8_t)character);
    nuvex_console_write_char(character);
}

void nuvex_serial_write(const char *text)
{
    if (text==0) return;
    while (*text!='\0') {
        if (*text=='\n') nuvex_serial_write_char('\r');
        nuvex_serial_write_char(*text++);
    }
}

/* Panic output is best-effort: a dead UART must never trap the panic handler. */
void nuvex_serial_panic_write_char(char character)
{
    for (uint32_t wait=0; wait<100000U; ++wait) {
        if ((nuvex_inb(COM1_LINE_STATUS)&0x20U)!=0U) {
            nuvex_outb(COM1_PORT,(uint8_t)character);
            return;
        }
        __asm__ volatile("pause");
    }
}

void nuvex_serial_panic_write(const char *text)
{
    if (text==0) return;
    while (*text!='\0') {
        if (*text=='\n') nuvex_serial_panic_write_char('\r');
        nuvex_serial_panic_write_char(*text++);
    }
}

int nuvex_serial_read_char(void)
{
    if (nuvex_console_is_active()) {
        int key=nuvex_keyboard_read_char();
        if (key>=0) return key;
    }
    if ((nuvex_inb(COM1_LINE_STATUS)&0x01U)==0U) return -1;
    return (int)nuvex_inb(COM1_PORT);
}
