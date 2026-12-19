#ifndef NUVEX_VM_H
#define NUVEX_VM_H

#include <stdint.h>

int nuvex_vm_initialize(uint64_t framebuffer_address, uint64_t framebuffer_size);
int nuvex_vm_protect_kernel(void);
int nuvex_vm_protect_boot_stack(void);

#endif
