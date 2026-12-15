#include <stdint.h>
#include <nuvex/timer.h>

#define PIT_CHANNEL_0 0x40U
#define PIT_COMMAND 0x43U
#define PIT_INPUT_HZ 1193182U
#define PIT_TARGET_HZ 100U

static volatile uint64_t ticks;

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

void nuvex_timer_initialize(void)
{
    uint16_t divisor = (uint16_t)(PIT_INPUT_HZ / PIT_TARGET_HZ);
    ticks = 0;
    outb(PIT_COMMAND, 0x36U);
    outb(PIT_CHANNEL_0, (uint8_t)(divisor & 0xFFU));
    outb(PIT_CHANNEL_0, (uint8_t)(divisor >> 8U));
}

void nuvex_timer_handle_irq(void)
{
    ++ticks;
}

uint64_t nuvex_timer_ticks(void)
{
    return ticks;
}

void nuvex_timer_wait_for_ticks(uint64_t count)
{
    uint64_t target = ticks + count;
    while (ticks < target) __asm__ volatile ("hlt" ::: "memory");
}
