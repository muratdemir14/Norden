#include "include/acpi.h"
#include <stddef.h>
#include <stdint.h>
#define ACPI_MAX_TABLE_SIZE (1024U * 1024U)
struct __attribute__((packed)) rsdp_v1 { char signature[8]; uint8_t checksum; char oem_id[6]; uint8_t revision; uint32_t rsdt_address; };
struct __attribute__((packed)) rsdp_v2 { struct rsdp_v1 first; uint32_t length; uint64_t xsdt_address; uint8_t extended_checksum; uint8_t reserved[3]; };
struct __attribute__((packed)) sdt_header { char signature[4]; uint32_t length; uint8_t revision, checksum; char oem_id[6], oem_table_id[8]; uint32_t oem_revision, creator_id, creator_revision; };
struct __attribute__((packed)) madt_header { struct sdt_header header; uint32_t lapic_address, flags; };
struct __attribute__((packed)) madt_entry { uint8_t type, length; };
static bool checksum_ok(const void *data, uint32_t length) {
    const uint8_t *bytes = data; uint8_t sum = 0;
    if (!data || length == 0 || length > ACPI_MAX_TABLE_SIZE) return false;
    for (uint32_t i = 0; i < length; ++i) sum = (uint8_t)(sum + bytes[i]);
    return sum == 0;
}
static const struct sdt_header *physical_table(uint64_t physical, uint64_t hhdm) {
    if (!physical || physical > UINT64_MAX - hhdm) return 0;
    const struct sdt_header *table = (const struct sdt_header *)(uintptr_t)(hhdm + physical);
    if (table->length < sizeof(*table) || table->length > ACPI_MAX_TABLE_SIZE) return 0;
    return checksum_ok(table, table->length) ? table : 0;
}
bool acpi_madt_init(const void *rsdp_pointer, uint64_t hhdm, struct acpi_madt_info *info) {
    if (!rsdp_pointer || !hhdm || !info) return false;
    const struct rsdp_v1 *rsdp = rsdp_pointer;
    static const char signature[8] = {'R','S','D',' ','P','T','R',' '};
    for (unsigned i = 0; i < 8; ++i) if (rsdp->signature[i] != signature[i]) return false;
    if (!checksum_ok(rsdp, sizeof(*rsdp))) return false;
    uint64_t root_physical = rsdp->rsdt_address; bool xsdt = false;
    if (rsdp->revision >= 2) {
        const struct rsdp_v2 *v2 = rsdp_pointer;
        if (v2->length < sizeof(*v2) || v2->length > 4096 || !checksum_ok(v2, v2->length)) return false;
        if (v2->xsdt_address) { root_physical = v2->xsdt_address; xsdt = true; }
    }
    const struct sdt_header *root = physical_table(root_physical, hhdm);
    if (!root || (xsdt ? __builtin_memcmp(root->signature, "XSDT", 4) : __builtin_memcmp(root->signature, "RSDT", 4))) return false;
    const uint32_t entry_size = xsdt ? 8U : 4U, payload = root->length - (uint32_t)sizeof(*root);
    if (payload % entry_size) return false;
    const uint8_t *entries = (const uint8_t *)root + sizeof(*root);
    const struct madt_header *madt = 0;
    for (uint32_t offset = 0; offset < payload; offset += entry_size) {
        uint64_t address = 0;
        if (xsdt) __builtin_memcpy(&address, entries + offset, 8);
        else { uint32_t a32; __builtin_memcpy(&a32, entries + offset, 4); address = a32; }
        const struct sdt_header *candidate = physical_table(address, hhdm);
        if (candidate && __builtin_memcmp(candidate->signature, "APIC", 4) == 0) { madt = (const struct madt_header *)candidate; break; }
    }
    if (!madt || madt->header.length < sizeof(*madt)) return false;
    info->local_apic_address = madt->lapic_address; info->flags = madt->flags;
    info->processor_count = 0; info->io_apic_count = 0; info->interrupt_override_count = 0;
    const uint8_t *cursor = (const uint8_t *)madt + sizeof(*madt), *end = (const uint8_t *)madt + madt->header.length;
    while (cursor < end) {
        if ((size_t)(end - cursor) < sizeof(struct madt_entry)) return false;
        const struct madt_entry *entry = (const struct madt_entry *)cursor;
        if (entry->length < 2 || (size_t)(end - cursor) < entry->length) return false;
        switch (entry->type) {
            case 0: if (entry->length < 8) return false; ++info->processor_count; break;
            case 1: if (entry->length < 12) return false; ++info->io_apic_count; break;
            case 2: if (entry->length < 10) return false; ++info->interrupt_override_count; break;
            default: break;
        }
        cursor += entry->length;
    }
    return info->local_apic_address != 0;
}
