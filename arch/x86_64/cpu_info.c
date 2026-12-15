#include <stdint.h>
#include <nuvex/cpu_info.h>
#include <nuvex/serial.h>

static void cpuid(uint32_t leaf, uint32_t subleaf, uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d)
{
    uint32_t eax, ebx, ecx, edx;
    __asm__ volatile ("cpuid"
        : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
        : "a"(leaf), "c"(subleaf)
        : "memory");
    *a = eax;
    *b = ebx;
    *c = ecx;
    *d = edx;
}

static void store_word(char *destination, uint32_t value)
{
    destination[0] = (char)(value & 0xFFU);
    destination[1] = (char)((value >> 8U) & 0xFFU);
    destination[2] = (char)((value >> 16U) & 0xFFU);
    destination[3] = (char)((value >> 24U) & 0xFFU);
}

void nuvex_cpu_info_initialize(void)
{
    uint32_t a, b, c, d;
    char vendor[13];
    char brand[49];

    cpuid(0, 0, &a, &b, &c, &d);
    uint32_t max_basic_leaf = a;
    store_word(&vendor[0], b);
    store_word(&vendor[4], d);
    store_word(&vendor[8], c);
    vendor[12] = '\0';

    for (uint32_t i = 0; i < sizeof(brand); ++i) brand[i] = '\0';
    cpuid(0x80000000U, 0, &a, &b, &c, &d);
    uint32_t max_extended_leaf = a;
    if (max_extended_leaf >= 0x80000004U) {
        for (uint32_t leaf = 0; leaf < 3U; ++leaf) {
            cpuid(0x80000002U + leaf, 0, &a, &b, &c, &d);
            store_word(&brand[leaf * 16U], a);
            store_word(&brand[leaf * 16U + 4U], b);
            store_word(&brand[leaf * 16U + 8U], c);
            store_word(&brand[leaf * 16U + 12U], d);
        }
    }

    nuvex_serial_write("CPU: Vendor: ");
    nuvex_serial_write(vendor);
    nuvex_serial_write("\n");
    if (brand[0] != '\0') {
        nuvex_serial_write("CPU: Model: ");
        nuvex_serial_write(brand);
        nuvex_serial_write("\n");
    }

    if (max_basic_leaf >= 1U) {
        cpuid(1, 0, &a, &b, &c, &d);
        nuvex_serial_write("CPU: Features:");
        if ((d & (1U << 26U)) != 0U) nuvex_serial_write(" SSE2");
        if ((d & (1U << 9U)) != 0U) nuvex_serial_write(" APIC");
        if ((c & (1U << 26U)) != 0U) nuvex_serial_write(" XSAVE");
        if ((c & (1U << 21U)) != 0U) nuvex_serial_write(" X2APIC");
        if (max_extended_leaf >= 0x80000001U) {
            cpuid(0x80000001U, 0, &a, &b, &c, &d);
            if ((d & (1U << 29U)) != 0U) nuvex_serial_write(" LONG_MODE");
            if ((d & (1U << 20U)) != 0U) nuvex_serial_write(" NX");
        }
        nuvex_serial_write("\n");
    }

    nuvex_serial_write("CPU: CPUID discovery completed.\n");
}
