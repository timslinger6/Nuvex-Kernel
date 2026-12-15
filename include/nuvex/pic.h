#ifndef NUVEX_PIC_H
#define NUVEX_PIC_H

#include <stdint.h>

void nuvex_pic_initialize(void);
void nuvex_pic_send_eoi(uint8_t irq);

#endif
