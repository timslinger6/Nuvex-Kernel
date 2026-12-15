#include <nuvex/heap.h>
#define HEAP_MAGIC UINT32_C(0x4E485031)
#define HEAP_ALIGNMENT 16U
typedef struct __attribute__((aligned(16))) heap_block { uint64_t size; struct heap_block *next; uint32_t magic; uint32_t free; } heap_block_t;
static uint8_t g_heap[NUVEX_HEAP_SIZE] __attribute__((aligned(16)));
static heap_block_t *g_first;
static uint64_t g_available;
static uint64_t align_up(uint64_t value) { return (value+(HEAP_ALIGNMENT-1U))&~(uint64_t)(HEAP_ALIGNMENT-1U); }
nuvex_heap_status_t nuvex_heap_init(void)
{
    g_first=(heap_block_t *)(void *)g_heap;
    g_first->size=NUVEX_HEAP_SIZE-sizeof(heap_block_t);
    g_first->next=0;
    g_first->magic=HEAP_MAGIC;
    g_first->free=1;
    g_available=g_first->size;
    return NUVEX_HEAP_OK;
}
void *nuvex_heap_allocate(uint64_t size)
{
    if(size==0 || size>NUVEX_HEAP_SIZE-sizeof(heap_block_t)) return 0;
    size=align_up(size);
    for(heap_block_t *block=g_first;block!=0;block=block->next) {
        if(block->magic!=HEAP_MAGIC) return 0;
        if(!block->free || block->size<size) continue;
        uint64_t remaining=block->size-size;
        if(remaining>sizeof(heap_block_t)+HEAP_ALIGNMENT) {
            heap_block_t *split=(heap_block_t *)(void *)((uint8_t *)(void *)(block+1)+size);
            split->size=remaining-sizeof(heap_block_t);
            split->next=block->next;
            split->magic=HEAP_MAGIC;
            split->free=1;
            block->next=split;
            block->size=size;
        }
        block->free=0;
        g_available-=block->size;
        return (void *)(block+1);
    }
    return 0;
}
nuvex_heap_status_t nuvex_heap_free(void *pointer)
{
    if(pointer==0) return NUVEX_HEAP_INVALID_ARGUMENT;
    heap_block_t *target=((heap_block_t *)pointer)-1;
    if((uint8_t *)(void *)target<g_heap || (uint8_t *)(void *)target>=g_heap+NUVEX_HEAP_SIZE || target->magic!=HEAP_MAGIC || target->free)
        return NUVEX_HEAP_INVALID_POINTER;
    target->free=1;
    g_available+=target->size;
    for(heap_block_t *block=g_first;block!=0 && block->next!=0;) {
        if(block->free && block->next->free && block->next->magic==HEAP_MAGIC) {
            block->size+=sizeof(heap_block_t)+block->next->size;
            block->next=block->next->next;
        } else block=block->next;
    }
    return NUVEX_HEAP_OK;
}
uint64_t nuvex_heap_available(void) { return g_available; }