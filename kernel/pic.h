#ifndef NOVA_PIC_H
#define NOVA_PIC_H
#include <stdint.h>
void pic_remap(void);
void pic_send_eoi(uint8_t irq);
void pic_set_mask(uint8_t irq, int masked);
#endif
