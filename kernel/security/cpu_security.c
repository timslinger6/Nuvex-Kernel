#include <stdint.h>
#include <nuvex/cpu_security.h>
#include <nuvex/serial.h>

#define CPUID_LEAF_STRUCTURED_FEATURES 7U
#define CPUID_EXTENDED_FEATURES 0x80000001U
#define CPUID_EXTENDED_MAX 0x80000000U
#define CR0_WRITE_PROTECT (UINT64_C(1) << 16U)
#define CR4_SMEP (UINT64_C(1) << 20U)
#define CR4_SMAP (UINT64_C(1) << 21U)
#define EFER_MSR 0xC0000080U
#define EFER_NXE (UINT64_C(1) << 11U)

static void cpuid(uint32_t leaf, uint32_t subleaf, uint32_t *a, uint32_t *b,
                  uint32_t *c, uint32_t *d)
{
    __asm__ volatile ("cpuid"
        : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d)
        : "a"(leaf), "c"(subleaf)
        : "memory");
}

static uint64_t read_msr(uint32_t msr)
{
    uint32_t low, high;
    __asm__ volatile ("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32U) | low;
}

static void write_msr(uint32_t msr, uint64_t value)
{
    uint32_t low = (uint32_t)value;
    uint32_t high = (uint32_t)(value >> 32U);
    __asm__ volatile ("wrmsr" : : "c"(msr), "a"(low), "d"(high) : "memory");
}

int nuvex_cpu_security_initialize(void)
{
    uint32_t a, b, c, d;
    uint32_t max_basic_leaf;
    uint32_t max_extended_leaf;
    uint32_t structured_features_b = 0;
    uint32_t extended_features_d = 0;
    uint64_t cr0, cr4;

    cpuid(0U, 0U, &max_basic_leaf, &b, &c, &d);
    cpuid(CPUID_EXTENDED_MAX, 0U, &max_extended_leaf, &b, &c, &d);

    if (max_basic_leaf >= CPUID_LEAF_STRUCTURED_FEATURES) {
        cpuid(CPUID_LEAF_STRUCTURED_FEATURES, 0U, &a, &structured_features_b, &c, &d);
    }
    if (max_extended_leaf >= CPUID_EXTENDED_FEATURES) {
        cpuid(CPUID_EXTENDED_FEATURES, 0U, &a, &b, &c, &extended_features_d);
    }

    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));
    if ((cr0 & CR0_WRITE_PROTECT) == 0U) {
        nuvex_serial_write("SECURITY: CR0.WP is not enabled.\n");
        return 0;
    }
    nuvex_serial_write("SECURITY: CR0.WP supervisor write protection active.\n");

    __asm__ volatile ("mov %%cr4, %0" : "=r"(cr4));
    if ((structured_features_b & (1U << 7U)) != 0U) {
        cr4 |= CR4_SMEP;
        nuvex_serial_write("SECURITY: SMEP supported and enabled.\n");
    } else {
        nuvex_serial_write("SECURITY: SMEP unavailable on this CPU.\n");
    }
    if ((structured_features_b & (1U << 20U)) != 0U) {
        cr4 |= CR4_SMAP;
        nuvex_serial_write("SECURITY: SMAP supported and enabled.\n");
    } else {
        nuvex_serial_write("SECURITY: SMAP unavailable on this CPU.\n");
    }
    __asm__ volatile ("mov %0, %%cr4" : : "r"(cr4) : "memory");
    __asm__ volatile ("mov %%cr4, %0" : "=r"(cr4));
    if ((structured_features_b & (1U << 7U)) != 0U && (cr4 & CR4_SMEP) == 0U) {
        nuvex_serial_write("SECURITY: SMEP enable verification failed.\\n");
        return 0;
    }
    if ((structured_features_b & (1U << 20U)) != 0U && (cr4 & CR4_SMAP) == 0U) {
        nuvex_serial_write("SECURITY: SMAP enable verification failed.\\n");
        return 0;
    }

    if ((extended_features_d & (1U << 20U)) != 0U) {
        uint64_t efer = read_msr(EFER_MSR);
        efer |= EFER_NXE;
        write_msr(EFER_MSR, efer);
        if ((read_msr(EFER_MSR) & EFER_NXE) == 0U) {
            nuvex_serial_write("SECURITY: Failed to enable EFER.NXE.\n");
            return 0;
        }
        nuvex_serial_write("SECURITY: NX capability present; EFER.NXE enabled.\n");
        nuvex_serial_write("SECURITY: NXE enabled; kernel page permissions are applied by the VM hardening stage.\n");
    } else {
        nuvex_serial_write("SECURITY: NX unavailable on this CPU.\n");
    }

    return 1;
}
