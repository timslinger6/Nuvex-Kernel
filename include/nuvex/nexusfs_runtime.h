#ifndef NUVEX_NEXUSFS_RUNTIME_H
#define NUVEX_NEXUSFS_RUNTIME_H

#include <stdint.h>

int nuvex_nexusfs_runtime_initialize(void);
int nuvex_nexusfs_register_shell_command(void);
uint32_t nuvex_nexusfs_runtime_capacity_blocks(void);

#endif
