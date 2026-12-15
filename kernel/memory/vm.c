#include <stdint.h>
#include <nuvex/pmm.h>
#include <nuvex/serial.h>
#include <nuvex/vm.h>

#define NUVEX_VM_IDENTITY_LIMIT NUVEX_PMM_MAX_PHYSICAL_MEMORY
#define NUVEX_VM_HUGE_PAGE_SIZE (UINT64_C(2) * 1024U * 1024U)
#define NUVEX_VM_ENTRIES 512U
#define NUVEX_VM_PDPT_ENTRIES 32U
#define NUVEX_PAGE_PRESENT 0x001ULL
#define NUVEX_PAGE_WRITABLE 0x002ULL
#define NUVEX_PAGE_HUGE 0x080ULL
#define NUVEX_PAGE_WRITE_THROUGH 0x008ULL
#define NUVEX_PAGE_CACHE_DISABLE 0x010ULL

static uint64_t *allocate_table(void)
{
    uint64_t physical = nuvex_pmm_allocate_page();
    if (physical == 0) return 0;

    volatile uint64_t *table = (volatile uint64_t *)(uintptr_t)physical;
    for (uint32_t i = 0; i < NUVEX_VM_ENTRIES; ++i) table[i] = 0;
    return (uint64_t *)(uintptr_t)physical;
}

int nuvex_vm_initialize(uint64_t framebuffer_address, uint64_t framebuffer_size)
{
    uint64_t *pml4 = allocate_table();
    uint64_t *pdpt = allocate_table();
    if (pml4 == 0 || pdpt == 0) return 0;

    pml4[0] = ((uint64_t)(uintptr_t)pdpt) | NUVEX_PAGE_PRESENT | NUVEX_PAGE_WRITABLE;

    for (uint32_t pdpt_index = 0; pdpt_index < NUVEX_VM_PDPT_ENTRIES; ++pdpt_index) {
        uint64_t *pd = allocate_table();
        if (pd == 0) return 0;

        pdpt[pdpt_index] = ((uint64_t)(uintptr_t)pd) | NUVEX_PAGE_PRESENT | NUVEX_PAGE_WRITABLE;
        uint64_t region_base = (uint64_t)pdpt_index * UINT64_C(0x40000000);

        for (uint32_t page_index = 0; page_index < NUVEX_VM_ENTRIES; ++page_index) {
            uint64_t physical = region_base + (uint64_t)page_index * NUVEX_VM_HUGE_PAGE_SIZE;
            pd[page_index] = physical | NUVEX_PAGE_PRESENT | NUVEX_PAGE_WRITABLE | NUVEX_PAGE_HUGE;
        }
    }

    if (framebuffer_address != 0 && framebuffer_size != 0 &&
        framebuffer_size <= UINT64_MAX - framebuffer_address) {
        uint64_t framebuffer_end = framebuffer_address + framebuffer_size;
        uint64_t first = framebuffer_address & ~(NUVEX_VM_HUGE_PAGE_SIZE - 1U);
        uint64_t last = (framebuffer_end - 1U) & ~(NUVEX_VM_HUGE_PAGE_SIZE - 1U);

        for (uint64_t physical = first; physical <= last && physical < NUVEX_VM_IDENTITY_LIMIT;
             physical += NUVEX_VM_HUGE_PAGE_SIZE) {
            uint32_t pdpt_index = (uint32_t)(physical / UINT64_C(0x40000000));
            uint32_t page_index = (uint32_t)((physical % UINT64_C(0x40000000)) / NUVEX_VM_HUGE_PAGE_SIZE);
            volatile uint64_t *pd = (volatile uint64_t *)(uintptr_t)(pdpt[pdpt_index] & ~0xFFFULL);
            pd[page_index] |= NUVEX_PAGE_WRITE_THROUGH | NUVEX_PAGE_CACHE_DISABLE;
            if (physical > UINT64_MAX - NUVEX_VM_HUGE_PAGE_SIZE) break;
        }
        nuvex_serial_write("VM: Framebuffer region mapped as uncached memory.\n");
    }

    uint64_t cr4;
    __asm__ volatile ("mov %%cr4, %0" : "=r"(cr4));
    cr4 |= (UINT64_C(1) << 5U);
    __asm__ volatile ("mov %0, %%cr4" : : "r"(cr4) : "memory");

    uint64_t cr0;
    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= (UINT64_C(1) << 16U);
    __asm__ volatile ("mov %0, %%cr0" : : "r"(cr0) : "memory");

    uint64_t root = (uint64_t)(uintptr_t)pml4;
    __asm__ volatile ("mov %0, %%cr3" : : "r"(root) : "memory");

    nuvex_serial_write("VM: 32 GiB identity map installed with 2 MiB pages.\n");
    nuvex_serial_write("VM: Nuvex page-table root loaded into CR3.\n");

    uint64_t test_page = nuvex_pmm_allocate_page();
    if (test_page == 0) return 0;
    volatile uint64_t *test_memory = (volatile uint64_t *)(uintptr_t)test_page;
    test_memory[0] = UINT64_C(0x4E55564558564D31);
    int valid = test_memory[0] == UINT64_C(0x4E55564558564D31);
    if (nuvex_pmm_free_page(test_page) != NUVEX_PMM_OK) return 0;
    if (!valid) return 0;

    nuvex_serial_write("VM: Identity mapping read/write self-test passed.\n");
    return 1;
}
