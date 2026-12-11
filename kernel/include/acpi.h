#ifndef NORDEN_ACPI_H
#define NORDEN_ACPI_H
#include <stdbool.h>
#include <stdint.h>
struct acpi_madt_info {
    uint64_t local_apic_address;
    uint32_t flags;
    uint32_t processor_count;
    uint32_t io_apic_count;
    uint32_t interrupt_override_count;
};
bool acpi_madt_init(const void *rsdp, uint64_t hhdm_offset, struct acpi_madt_info *info);
#endif
