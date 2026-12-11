#ifndef NORDEN_IRQ_H
#define NORDEN_IRQ_H
#include <stdint.h>
typedef void (*irq_handler_t)(void);
void irq_init(void);
void irq_register_handler(uint8_t irq, irq_handler_t handler);
uint64_t irq_timer_ticks(void);
uint64_t irq_apic_timer_ticks(void);
uint64_t norden_uptime_ms(void);
void norden_sleep(uint64_t milliseconds);
uint64_t *irq_dispatch(uint64_t vector, uint64_t *interrupt_frame);
#endif
