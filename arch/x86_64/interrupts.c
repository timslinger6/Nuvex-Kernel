#include <stdint.h>
#include <nuvex/interrupts.h>
#include <nuvex/keyboard.h>
#include <nuvex/pic.h>
#include <nuvex/panic.h>
#include <nuvex/serial.h>
#include <nuvex/timer.h>

_Noreturn void nuvex_exception_dispatch(uint64_t vector, uint64_t error_code)
{
    static const char digits[] = "0123456789ABCDEF";
    char buffer[16];

    nuvex_serial_write("\nCPU EXCEPTION: vector=0x");
    for (uint32_t i = 0; i < 16U; ++i) buffer[15U - i] = digits[(vector >> (i * 4U)) & 0xFU];
    for (uint32_t i = 0; i < 16U; ++i) nuvex_serial_write_char(buffer[i]);
    nuvex_serial_write(" error=0x");
    for (uint32_t i = 0; i < 16U; ++i) buffer[15U - i] = digits[(error_code >> (i * 4U)) & 0xFU];
    for (uint32_t i = 0; i < 16U; ++i) nuvex_serial_write_char(buffer[i]);
    nuvex_serial_write("\n");

    nuvex_panic("UNHANDLED CPU EXCEPTION");
}

void nuvex_irq_dispatch(uint64_t vector)
{
    if (vector < 32U || vector > 47U) return;
    uint8_t irq = (uint8_t)(vector - 32U);

    if (irq == 0U) nuvex_timer_handle_irq();
    else if (irq == 1U) nuvex_keyboard_handle_irq();

    nuvex_pic_send_eoi(irq);
}

void nuvex_interrupts_initialize(void)
{
    __asm__ volatile ("cli" ::: "memory");
    nuvex_pic_initialize();
    nuvex_keyboard_initialize();
    nuvex_timer_initialize();
    __asm__ volatile ("sti" ::: "memory");
    nuvex_serial_write("PIC: Legacy interrupt controller remapped; IRQ0 and IRQ1 enabled.\n");
    nuvex_serial_write("PIT: Programmable interval timer configured for 100 Hz.\n");
}
