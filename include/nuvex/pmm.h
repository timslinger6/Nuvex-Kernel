#ifndef NUVEX_PMM_H
#define NUVEX_PMM_H
#include <stdint.h>
#define NUVEX_PMM_PAGE_SIZE 4096U
#define NUVEX_PMM_MAX_PHYSICAL_MEMORY (UINT64_C(32) * 1024U * 1024U * 1024U)
typedef enum { NUVEX_PMM_OK=0, NUVEX_PMM_INVALID_ARGUMENT, NUVEX_PMM_OUT_OF_MEMORY, NUVEX_PMM_INVALID_ADDRESS } nuvex_pmm_status_t;
nuvex_pmm_status_t nuvex_pmm_init(uint64_t memory_map_address,uint64_t memory_map_size,uint64_t descriptor_size);
uint64_t nuvex_pmm_allocate_page(void);
nuvex_pmm_status_t nuvex_pmm_free_page(uint64_t physical_address);
uint64_t nuvex_pmm_free_pages(void);
uint64_t nuvex_pmm_total_pages(void);
#endif
