#ifndef NORDEN_APIC_H
#define NORDEN_APIC_H
#include <stdbool.h>
#include <stdint.h>
bool lapic_init(uint64_t hhdm_offset, uint64_t madt_apic_address);
bool lapic_is_enabled(void);
uint32_t lapic_id(void);
bool lapic_timer_calibration_begin(void);
uint32_t lapic_timer_calibration_finish(uint64_t pit_ticks);
bool lapic_timer_start(uint8_t vector, uint32_t initial_count);
void lapic_timer_stop(void);
void lapic_eoi(void);
#endif
