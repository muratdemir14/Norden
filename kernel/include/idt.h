#ifndef NORDEN_IDT_H
#define NORDEN_IDT_H
#include <stdint.h>
void idt_init(void);
void exception_dispatch(uint64_t vector, uint64_t error_code);
#endif
