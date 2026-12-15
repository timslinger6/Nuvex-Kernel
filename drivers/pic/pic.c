#include <stdint.h>
#include <nuvex/pic.h>

#define PIC_MASTER_COMMAND 0x20U
#define PIC_MASTER_DATA 0x21U
#define PIC_SLAVE_COMMAND 0xA0U
#define PIC_SLAVE_DATA 0xA1U

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline void io_wait(void)
{
    outb(0x80U, 0);
}

void nuvex_pic_initialize(void)
{
    uint8_t master_mask = 0xFFU;
    uint8_t slave_mask = 0xFFU;

    outb(PIC_MASTER_DATA, master_mask);
    outb(PIC_SLAVE_DATA, slave_mask);

    outb(PIC_MASTER_COMMAND, 0x11U);
    io_wait();
    outb(PIC_SLAVE_COMMAND, 0x11U);
    io_wait();
    outb(PIC_MASTER_DATA, 0x20U);
    io_wait();
    outb(PIC_SLAVE_DATA, 0x28U);
    io_wait();
    outb(PIC_MASTER_DATA, 0x04U);
    io_wait();
    outb(PIC_SLAVE_DATA, 0x02U);
    io_wait();
    outb(PIC_MASTER_DATA, 0x01U);
    io_wait();
    outb(PIC_SLAVE_DATA, 0x01U);
    io_wait();

    outb(PIC_MASTER_DATA, 0xFCU);
    outb(PIC_SLAVE_DATA, 0xFFU);
}

void nuvex_pic_send_eoi(uint8_t irq)
{
    if (irq >= 8U) outb(PIC_SLAVE_COMMAND, 0x20U);
    outb(PIC_MASTER_COMMAND, 0x20U);
}
