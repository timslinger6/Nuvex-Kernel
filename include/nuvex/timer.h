#ifndef NUVEX_TIMER_H
#define NUVEX_TIMER_H

#include <stdint.h>

void nuvex_timer_initialize(void);
void nuvex_timer_handle_irq(void);
uint64_t nuvex_timer_ticks(void);
void nuvex_timer_wait_for_ticks(uint64_t count);

#endif
