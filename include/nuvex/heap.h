#ifndef NUVEX_HEAP_H
#define NUVEX_HEAP_H
#include <stdint.h>
#define NUVEX_HEAP_SIZE (256U * 1024U)
typedef enum { NUVEX_HEAP_OK=0, NUVEX_HEAP_INVALID_ARGUMENT, NUVEX_HEAP_OUT_OF_MEMORY, NUVEX_HEAP_INVALID_POINTER } nuvex_heap_status_t;
nuvex_heap_status_t nuvex_heap_init(void);
void *nuvex_heap_allocate(uint64_t size);
nuvex_heap_status_t nuvex_heap_free(void *pointer);
uint64_t nuvex_heap_available(void);
#endif
