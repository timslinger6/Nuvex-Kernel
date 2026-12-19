#include <stdint.h>
#include <nuvex/pmm.h>
#include <nuvex/serial.h>
#include <nuvex/vm.h>

#define NUVEX_VM_IDENTITY_LIMIT NUVEX_PMM_MAX_PHYSICAL_MEMORY
#define NUVEX_VM_HUGE_PAGE_SIZE (UINT64_C(2) * 1024U * 1024U)
#define NUVEX_VM_ENTRIES 512U
#define NUVEX_VM_PDPT_ENTRIES 32U
#define NUVEX_PAGE_PRESENT (UINT64_C(1) << 0U)
#define NUVEX_PAGE_WRITABLE (UINT64_C(1) << 1U)
#define NUVEX_PAGE_WRITE_THROUGH (UINT64_C(1) << 3U)
#define NUVEX_PAGE_CACHE_DISABLE (UINT64_C(1) << 4U)
#define NUVEX_PAGE_HUGE (UINT64_C(1) << 7U)
#define NUVEX_PAGE_NX (UINT64_C(1) << 63U)
#define NUVEX_PAGE_ADDRESS_MASK UINT64_C(0x000FFFFFFFFFF000)
#define NUVEX_HUGE_ADDRESS_MASK UINT64_C(0x000FFFFFFFE00000)
#define NUVEX_EFER_MSR 0xC0000080U
#define NUVEX_EFER_NXE (UINT64_C(1) << 11U)

extern uint8_t __kernel_start[];
extern uint8_t __kernel_text_start[];
extern uint8_t __kernel_text_end[];
extern uint8_t __kernel_rodata_start[];
extern uint8_t __kernel_rodata_end[];
extern uint8_t __kernel_data_start[];
extern uint8_t __kernel_data_end[];
extern uint8_t __kernel_bss_start[];
extern uint8_t __kernel_bss_end[];
extern uint8_t __kernel_end[];
extern uint8_t nuvex_boot_stack_guard_start[];
extern uint8_t nuvex_boot_stack_start[];
extern uint8_t nuvex_boot_stack_top[];

static uint64_t *g_pml4;
static uint64_t *g_pdpt;
static uint64_t *g_first_pd;
static int g_nx_enabled;

static uint64_t read_msr(uint32_t msr)
{
    uint32_t low;
    uint32_t high;
    __asm__ volatile ("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32U) | low;
}

static uint64_t *allocate_table(void)
{
    uint64_t physical = nuvex_pmm_allocate_page();
    if (physical == 0) return 0;

    volatile uint64_t *table = (volatile uint64_t *)(uintptr_t)physical;
    for (uint32_t i = 0; i < NUVEX_VM_ENTRIES; ++i) table[i] = 0;
    return (uint64_t *)(uintptr_t)physical;
}

static int split_huge_page(uint32_t pd_index)
{
    uint64_t old_entry = g_first_pd[pd_index];
    if ((old_entry & NUVEX_PAGE_PRESENT) == 0U) return 0;
    if ((old_entry & NUVEX_PAGE_HUGE) == 0U) return 1;

    uint64_t *page_table = allocate_table();
    if (page_table == 0) return 0;

    uint64_t base = old_entry & NUVEX_HUGE_ADDRESS_MASK;
    uint64_t flags = NUVEX_PAGE_PRESENT | NUVEX_PAGE_WRITABLE |
        (old_entry & (NUVEX_PAGE_WRITE_THROUGH | NUVEX_PAGE_CACHE_DISABLE));

    for (uint32_t i = 0; i < NUVEX_VM_ENTRIES; ++i) {
        page_table[i] = base + (uint64_t)i * NUVEX_PMM_PAGE_SIZE + flags;
    }

    g_first_pd[pd_index] = ((uint64_t)(uintptr_t)page_table) |
        NUVEX_PAGE_PRESENT | NUVEX_PAGE_WRITABLE;
    return 1;
}

static uint64_t *kernel_pte(uint64_t virtual_address)
{
    if (virtual_address >= UINT64_C(0x40000000)) return 0;

    uint32_t pd_index = (uint32_t)(virtual_address / NUVEX_VM_HUGE_PAGE_SIZE);
    uint32_t pt_index = (uint32_t)((virtual_address % NUVEX_VM_HUGE_PAGE_SIZE) /
        NUVEX_PMM_PAGE_SIZE);

    if (pd_index >= NUVEX_VM_ENTRIES || !split_huge_page(pd_index)) return 0;

    uint64_t *page_table = (uint64_t *)(uintptr_t)
        (g_first_pd[pd_index] & NUVEX_PAGE_ADDRESS_MASK);
    return &page_table[pt_index];
}

static int page_in_range(uint64_t page, uint64_t start, uint64_t end)
{
    return page >= start && page < end;
}

int nuvex_vm_initialize(uint64_t framebuffer_address, uint64_t framebuffer_size)
{
    uint64_t *pml4 = allocate_table();
    uint64_t *pdpt = allocate_table();
    if (pml4 == 0 || pdpt == 0) return 0;

    g_pml4 = pml4;
    g_pdpt = pdpt;
    g_first_pd = 0;
    g_nx_enabled = 0;

    pml4[0] = ((uint64_t)(uintptr_t)pdpt) |
        NUVEX_PAGE_PRESENT | NUVEX_PAGE_WRITABLE;

    for (uint32_t pdpt_index = 0; pdpt_index < NUVEX_VM_PDPT_ENTRIES; ++pdpt_index) {
        uint64_t *pd = allocate_table();
        if (pd == 0) return 0;

        pdpt[pdpt_index] = ((uint64_t)(uintptr_t)pd) |
            NUVEX_PAGE_PRESENT | NUVEX_PAGE_WRITABLE;
        if (pdpt_index == 0U) g_first_pd = pd;

        uint64_t region_base = (uint64_t)pdpt_index * UINT64_C(0x40000000);
        for (uint32_t page_index = 0; page_index < NUVEX_VM_ENTRIES; ++page_index) {
            uint64_t physical = region_base +
                (uint64_t)page_index * NUVEX_VM_HUGE_PAGE_SIZE;
            pd[page_index] = physical | NUVEX_PAGE_PRESENT |
                NUVEX_PAGE_WRITABLE | NUVEX_PAGE_HUGE;
        }
    }

    if (framebuffer_address != 0 && framebuffer_size != 0 &&
        framebuffer_size <= UINT64_MAX - framebuffer_address) {
        uint64_t framebuffer_end = framebuffer_address + framebuffer_size;
        uint64_t first = framebuffer_address & ~(NUVEX_VM_HUGE_PAGE_SIZE - 1U);
        uint64_t last = (framebuffer_end - 1U) & ~(NUVEX_VM_HUGE_PAGE_SIZE - 1U);

        for (uint64_t physical = first;
             physical <= last && physical < NUVEX_VM_IDENTITY_LIMIT;
             physical += NUVEX_VM_HUGE_PAGE_SIZE) {
            uint32_t pdpt_index = (uint32_t)(physical / UINT64_C(0x40000000));
            uint32_t page_index = (uint32_t)((physical % UINT64_C(0x40000000)) /
                NUVEX_VM_HUGE_PAGE_SIZE);
            volatile uint64_t *pd = (volatile uint64_t *)(uintptr_t)
                (pdpt[pdpt_index] & NUVEX_PAGE_ADDRESS_MASK);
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

int nuvex_vm_protect_kernel(void)
{
    if (g_pml4 == 0 || g_pdpt == 0 || g_first_pd == 0) return 0;

    uint64_t nx_state = read_msr(NUVEX_EFER_MSR);
    g_nx_enabled = (nx_state & NUVEX_EFER_NXE) != 0U;

    uint64_t kernel_start = (uint64_t)(uintptr_t)__kernel_start;
    uint64_t kernel_end = (uint64_t)(uintptr_t)__kernel_end;
    uint64_t text_start = (uint64_t)(uintptr_t)__kernel_text_start;
    uint64_t text_end = (uint64_t)(uintptr_t)__kernel_text_end;
    uint64_t rodata_start = (uint64_t)(uintptr_t)__kernel_rodata_start;
    uint64_t rodata_end = (uint64_t)(uintptr_t)__kernel_rodata_end;
    uint64_t data_start = (uint64_t)(uintptr_t)__kernel_data_start;
    uint64_t data_end = (uint64_t)(uintptr_t)__kernel_data_end;
    uint64_t bss_start = (uint64_t)(uintptr_t)__kernel_bss_start;
    uint64_t bss_end = (uint64_t)(uintptr_t)__kernel_bss_end;
    uint64_t stack_guard = (uint64_t)(uintptr_t)nuvex_boot_stack_guard_start;
    uint64_t stack_start = (uint64_t)(uintptr_t)nuvex_boot_stack_start;
    uint64_t stack_top = (uint64_t)(uintptr_t)nuvex_boot_stack_top;

    if (kernel_start == 0U || kernel_end <= kernel_start ||
        kernel_end > UINT64_C(0x40000000) ||
        text_start < kernel_start || text_end < text_start ||
        rodata_start < text_end || rodata_end < rodata_start ||
        data_start < rodata_end || data_end < data_start ||
        bss_start < data_end || bss_end < bss_start || bss_end > kernel_end ||
        stack_guard < bss_start || stack_start != stack_guard + NUVEX_PMM_PAGE_SIZE ||
        stack_top <= stack_start || stack_top > bss_end ||
        (stack_guard & (NUVEX_PMM_PAGE_SIZE - 1U)) != 0U) {
        nuvex_serial_write("VM SECURITY: Invalid kernel section boundaries.\n");
        return 0;
    }

    uint64_t first_page = kernel_start & ~(uint64_t)(NUVEX_PMM_PAGE_SIZE - 1U);
    uint64_t end_page = (kernel_end + NUVEX_PMM_PAGE_SIZE - 1U) &
        ~(uint64_t)(NUVEX_PMM_PAGE_SIZE - 1U);

    for (uint64_t page = first_page; page < end_page; page += NUVEX_PMM_PAGE_SIZE) {
        uint64_t *entry = kernel_pte(page);
        if (entry == 0) {
            nuvex_serial_write("VM SECURITY: Could not split kernel huge-page mapping.\n");
            return 0;
        }

        uint64_t flags = NUVEX_PAGE_PRESENT;
        if (!page_in_range(page, text_start, text_end)) {
            if (page_in_range(page, data_start, data_end) ||
                page_in_range(page, bss_start, bss_end) ||
                (!page_in_range(page, rodata_start, rodata_end) &&
                 !page_in_range(page, text_start, text_end))) {
                flags |= NUVEX_PAGE_WRITABLE;
            }
        }

        if (g_nx_enabled && !page_in_range(page, text_start, text_end)) {
            flags |= NUVEX_PAGE_NX;
        }

        uint64_t physical = page & NUVEX_PAGE_ADDRESS_MASK;
        *entry = physical | flags;
    }

    uint64_t *stack_guard_pte = kernel_pte(stack_guard);
    if (stack_guard_pte == 0) return 0;
    *stack_guard_pte = 0;

    __asm__ volatile ("mov %%cr3, %%rax; mov %%rax, %%cr3" ::: "rax", "memory");

    uint64_t *text_pte = kernel_pte(text_start);
    uint64_t *rodata_pte = rodata_start < rodata_end ? kernel_pte(rodata_start) : 0;
    uint64_t *data_pte = data_start < data_end ? kernel_pte(data_start) : 0;
    uint64_t *bss_pte = stack_start < bss_end ? kernel_pte(stack_start) : 0;

    if (text_pte == 0 || (*text_pte & NUVEX_PAGE_WRITABLE) != 0U ||
        (*text_pte & NUVEX_PAGE_PRESENT) == 0U ||
        (g_nx_enabled && (*text_pte & NUVEX_PAGE_NX) != 0U)) return 0;

    if (rodata_pte != 0 &&
        (((*rodata_pte & NUVEX_PAGE_WRITABLE) != 0U) ||
         (g_nx_enabled && (*rodata_pte & NUVEX_PAGE_NX) == 0U))) return 0;

    if (data_pte != 0 &&
        (((*data_pte & NUVEX_PAGE_WRITABLE) == 0U) ||
         (g_nx_enabled && (*data_pte & NUVEX_PAGE_NX) == 0U))) return 0;

    if (bss_pte != 0 &&
        (((*bss_pte & NUVEX_PAGE_WRITABLE) == 0U) ||
         (g_nx_enabled && (*bss_pte & NUVEX_PAGE_NX) == 0U))) return 0;

    nuvex_serial_write("VM SECURITY: Kernel mappings split into 4 KiB pages.\n");
    nuvex_serial_write("VM SECURITY: Kernel text is read-only and executable.\n");
    nuvex_serial_write("VM SECURITY: Kernel read-only data is write-protected.\n");
    if (g_nx_enabled) {
        nuvex_serial_write("VM SECURITY: Kernel data and BSS are non-executable (NX).\n");
    } else {
        nuvex_serial_write("VM SECURITY: NX unavailable; data execution cannot be blocked.\n");
    }
    if (*stack_guard_pte != 0U) return 0;
    if ((stack_start & (NUVEX_PMM_PAGE_SIZE - 1U)) != 0U ||
        (stack_top & 15U) != 0U) return 0;
    nuvex_serial_write("VM SECURITY: Boot stack guard page is unmapped.\n");
    nuvex_serial_write("VM SECURITY: Kernel page permission self-test passed.\n");
    return 1;
}
