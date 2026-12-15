#include <nuvex/pmm.h>
#define PMM_MAX_PAGES (NUVEX_PMM_MAX_PHYSICAL_MEMORY / NUVEX_PMM_PAGE_SIZE)
#define PMM_BITMAP_BYTES (PMM_MAX_PAGES / 8U)
#define UEFI_MEMORY_CONVENTIONAL 7U
#define RESERVED_LOW_PAGES (UINT64_C(0x100000) / NUVEX_PMM_PAGE_SIZE)
typedef struct { uint32_t type; uint32_t padding; uint64_t physical_start; uint64_t virtual_start; uint64_t number_of_pages; uint64_t attributes; } uefi_memory_descriptor_t;
static uint8_t g_bitmap[PMM_BITMAP_BYTES];
static uint8_t g_managed[PMM_BITMAP_BYTES];
static uint64_t g_free_pages;
static uint64_t g_total_pages;
static int bit_get(const uint8_t *map,uint64_t page) { return (map[page>>3U]&(uint8_t)(1U<<(page&7U)))!=0; }
static void bit_set(uint8_t *map,uint64_t page) { map[page>>3U]|=(uint8_t)(1U<<(page&7U)); }
static void bit_clear(uint8_t *map,uint64_t page) { map[page>>3U]&=(uint8_t)~(1U<<(page&7U)); }
nuvex_pmm_status_t nuvex_pmm_init(uint64_t map_address,uint64_t map_size,uint64_t descriptor_size)
{
 if(map_address==0||map_size==0||descriptor_size<sizeof(uefi_memory_descriptor_t)||map_size%descriptor_size!=0) return NUVEX_PMM_INVALID_ARGUMENT;
 for(uint64_t i=0;i<PMM_BITMAP_BYTES;++i) { g_bitmap[i]=0xFFU; g_managed[i]=0; }
 g_free_pages=0; g_total_pages=0;
 const uint8_t *map=(const uint8_t *)(uintptr_t)map_address;
 for(uint64_t i=0;i<map_size/descriptor_size;++i) {
  const uefi_memory_descriptor_t *d=(const uefi_memory_descriptor_t *)(const void *)(map+i*descriptor_size);
  if(d->type!=UEFI_MEMORY_CONVENTIONAL||d->number_of_pages==0||d->physical_start>=NUVEX_PMM_MAX_PHYSICAL_MEMORY) continue;
  uint64_t first=d->physical_start/NUVEX_PMM_PAGE_SIZE, pages=d->number_of_pages;
  if(pages>PMM_MAX_PAGES-first) pages=PMM_MAX_PAGES-first;
  for(uint64_t p=0;p<pages;++p) {
   uint64_t page=first+p; if(page<RESERVED_LOW_PAGES) continue;
   if(!bit_get(g_managed,page)) { bit_set(g_managed,page); ++g_total_pages; }
   if(bit_get(g_bitmap,page)) { bit_clear(g_bitmap,page); ++g_free_pages; }
  }
 }
 return NUVEX_PMM_OK;
}
uint64_t nuvex_pmm_allocate_page(void)
{
 if(g_free_pages==0) return 0;
 for(uint64_t i=RESERVED_LOW_PAGES;i<PMM_MAX_PAGES;++i)
  if(bit_get(g_managed,i)&&!bit_get(g_bitmap,i)) { bit_set(g_bitmap,i); --g_free_pages; return i*NUVEX_PMM_PAGE_SIZE; }
 return 0;
}
nuvex_pmm_status_t nuvex_pmm_free_page(uint64_t address)
{
 if(address==0||address%NUVEX_PMM_PAGE_SIZE!=0||address>=NUVEX_PMM_MAX_PHYSICAL_MEMORY) return NUVEX_PMM_INVALID_ADDRESS;
 uint64_t page=address/NUVEX_PMM_PAGE_SIZE;
 if(page<RESERVED_LOW_PAGES||!bit_get(g_managed,page)||!bit_get(g_bitmap,page)) return NUVEX_PMM_INVALID_ADDRESS;
 bit_clear(g_bitmap,page); ++g_free_pages; return NUVEX_PMM_OK;
}
uint64_t nuvex_pmm_free_pages(void) { return g_free_pages; }
uint64_t nuvex_pmm_total_pages(void) { return g_total_pages; }
