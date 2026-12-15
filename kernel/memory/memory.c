#include <nuvex/memory.h>
#include <nuvex/heap.h>
#include <nuvex/pmm.h>
#include <nuvex/serial.h>
int nuvex_memory_initialize(uint64_t map_address,uint64_t map_size,uint64_t descriptor_size)
{
    if(nuvex_pmm_init(map_address,map_size,descriptor_size)!=NUVEX_PMM_OK) return 0;
    if(nuvex_heap_init()!=NUVEX_HEAP_OK) return 0;
    uint64_t page=nuvex_pmm_allocate_page();
    if(page==0) return 0;
    if(nuvex_pmm_free_page(page)!=NUVEX_PMM_OK) return 0;
    void *first=nuvex_heap_allocate(128);
    void *second=nuvex_heap_allocate(256);
    if(first==0 || second==0) return 0;
    if(nuvex_heap_free(first)!=NUVEX_HEAP_OK || nuvex_heap_free(second)!=NUVEX_HEAP_OK) return 0;
    nuvex_serial_write("PMM: UEFI conventional memory initialized.\n");
    nuvex_serial_write("PMM: Physical page allocate/free self-test passed.\n");
    nuvex_serial_write("Heap: 256 KiB kernel heap initialized.\n");
    nuvex_serial_write("Heap: Allocate/free self-test passed.\n");
    return 1;
}
