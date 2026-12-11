#ifndef NORDEN_APIC_H
#define NORDEN_APIC_H
#include <stdbool.h>
#include <stdint.h>
bool lapic_init(uint64_t hhdm_offset, uint64_t madt_apic_address);
bool lapic_is_enabled(void);
uint32_t lapic_id(void);
#endif
