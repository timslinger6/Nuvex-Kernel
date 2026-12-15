#include <stdint.h>
#include <nuvex/descriptors.h>
#include <nuvex/panic.h>
#include <nuvex/serial.h>

#define NUVEX_IDT_ENTRIES 256U
#define NUVEX_EXCEPTION_COUNT 32U
#define NUVEX_IRQ_COUNT 16U
#define NUVEX_KERNEL_CODE_SELECTOR 0x08U

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint64_t base;
} nuvex_descriptor_pointer_t;

typedef struct __attribute__((packed)) {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t ist;
    uint8_t attributes;
    uint16_t offset_middle;
    uint32_t offset_high;
    uint32_t reserved;
} nuvex_idt_gate_t;

static uint64_t gdt[3] __attribute__((aligned(16))) = {
    0x0000000000000000ULL,
    0x00AF9A000000FFFFULL,
    0x00CF92000000FFFFULL
};

static nuvex_idt_gate_t idt[NUVEX_IDT_ENTRIES] __attribute__((aligned(16)));

extern void nuvex_gdt_load(const nuvex_descriptor_pointer_t *pointer);
extern void nuvex_idt_load(const nuvex_descriptor_pointer_t *pointer);
extern void (*nuvex_isr_stub_table[NUVEX_EXCEPTION_COUNT])(void);
extern void (*nuvex_irq_stub_table[NUVEX_IRQ_COUNT])(void);

static void set_idt_gate(uint32_t vector, uintptr_t handler)
{
    nuvex_idt_gate_t *gate = &idt[vector];
    gate->offset_low = (uint16_t)(handler & 0xFFFFU);
    gate->selector = NUVEX_KERNEL_CODE_SELECTOR;
    gate->ist = 0;
    gate->attributes = 0x8EU;
    gate->offset_middle = (uint16_t)((handler >> 16U) & 0xFFFFU);
    gate->offset_high = (uint32_t)(handler >> 32U);
    gate->reserved = 0;
}

void nuvex_descriptors_initialize(void)
{
    nuvex_descriptor_pointer_t gdtr = {
        .limit = (uint16_t)(sizeof(gdt) - 1U),
        .base = (uint64_t)(uintptr_t)gdt
    };
    nuvex_descriptor_pointer_t idtr = {
        .limit = (uint16_t)(sizeof(idt) - 1U),
        .base = (uint64_t)(uintptr_t)idt
    };

    nuvex_gdt_load(&gdtr);

    for (uint32_t vector = 0; vector < NUVEX_IDT_ENTRIES; ++vector) {
        idt[vector].offset_low = 0;
        idt[vector].selector = NUVEX_KERNEL_CODE_SELECTOR;
        idt[vector].ist = 0;
        idt[vector].attributes = 0;
        idt[vector].offset_middle = 0;
        idt[vector].offset_high = 0;
        idt[vector].reserved = 0;
    }

    for (uint32_t vector = 0; vector < NUVEX_EXCEPTION_COUNT; ++vector)
        set_idt_gate(vector, (uintptr_t)nuvex_isr_stub_table[vector]);

    for (uint32_t irq = 0; irq < NUVEX_IRQ_COUNT; ++irq)
        set_idt_gate(32U + irq, (uintptr_t)nuvex_irq_stub_table[irq]);

    nuvex_idt_load(&idtr);
    nuvex_serial_write("GDT: Kernel code and data segments loaded.\n");
    nuvex_serial_write("IDT: 32 CPU exception and 16 hardware IRQ gates installed.\n");
}
