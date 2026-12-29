#ifndef IDT_H
#define IDT_H
#include <stdint.h>

extern volatile uint64_t clock_counter;

void init_idt(void);
void irq_unmask(uint8_t irq);
void irq_mask(uint8_t irq);

#endif