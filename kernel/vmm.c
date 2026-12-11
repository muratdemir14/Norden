#include "include/vmm.h"
#define PAGE_ADDRESS_MASK 0x000FFFFFFFFFF000ULL
#define PAGE_TABLE_ENTRIES 512ULL
static uint64_t hhdm_base;
static bool initialized;

static bool is_canonical(uint64_t address) {
    const uint64_t upper = address >> 48;
    return ((address & (1ULL << 47)) == 0) ? upper == 0 : upper == 0xFFFF;
}
static uint64_t *physical_to_virtual(uint64_t physical) {
    if (physical > UINT64_MAX - hhdm_base) return 0;
    return (uint64_t *)(uintptr_t)(hhdm_base + physical);
}
uint64_t vmm_read_cr3(void) {
    uint64_t cr3;
    __asm__ volatile ("mov %%cr3, %0" : "=r"(cr3));
    return cr3 & PAGE_ADDRESS_MASK;
}
static uint64_t *current_pml4(void) {
    return physical_to_virtual(vmm_read_cr3());
}
static uint64_t *allocate_table(uint64_t *physical_out) {
    const uint64_t physical = pmm_alloc_page();
    if (physical == 0) return 0;
    uint64_t *table = physical_to_virtual(physical);
    if (table == 0) {
        (void)pmm_free_page(physical);
        return 0;
    }
    for (uint64_t i = 0; i < PAGE_TABLE_ENTRIES; ++i) table[i] = 0;
    *physical_out = physical;
    return table;
}
static bool walk(uint64_t address, bool create, uint64_t **leaf) {
    if (!initialized || !is_canonical(address) || leaf == 0) return false;
    uint64_t *table = current_pml4();
    if (table == 0) return false;
    const uint16_t indexes[4] = {
        (uint16_t)((address >> 39) & 0x1FF),
        (uint16_t)((address >> 30) & 0x1FF),
        (uint16_t)((address >> 21) & 0x1FF),
        (uint16_t)((address >> 12) & 0x1FF)
    };
    for (unsigned level = 0; level < 3; ++level) {
        uint64_t entry = table[indexes[level]];
        if ((entry & VMM_PAGE_PRESENT) == 0) {
            if (!create) return false;
            uint64_t next_physical = 0;
            uint64_t *next = allocate_table(&next_physical);
            if (next == 0) return false;
            table[indexes[level]] = (next_physical & PAGE_ADDRESS_MASK) |
                VMM_PAGE_PRESENT | VMM_PAGE_WRITABLE;
            entry = table[indexes[level]];
        } else if ((entry & (1ULL << 7)) != 0) {
            return false; /* Existing huge pages are not split yet. */
        }
        table = physical_to_virtual(entry & PAGE_ADDRESS_MASK);
        if (table == 0) return false;
    }
    *leaf = &table[indexes[3]];
    return true;
}
bool vmm_init(uint64_t hhdm_offset) {
    if (initialized || hhdm_offset == 0) return false;
    hhdm_base = hhdm_offset;
    if (current_pml4() == 0) { hhdm_base = 0; return false; }
    initialized = true;
    return true;
}
bool vmm_map_page(uint64_t va, uint64_t pa, uint64_t flags) {
    if (!initialized || (va & 0xFFFULL) || (pa & 0xFFFULL) ||
        (pa & ~PAGE_ADDRESS_MASK) || !is_canonical(va)) return false;
    uint64_t *pte;
    if (!walk(va, true, &pte) || (*pte & VMM_PAGE_PRESENT)) return false;
    *pte = (pa & PAGE_ADDRESS_MASK) |
        (flags & (VMM_PAGE_WRITABLE | VMM_PAGE_USER | VMM_PAGE_WRITE_THROUGH |
                  VMM_PAGE_CACHE_DISABLE | VMM_PAGE_NO_EXECUTE)) |
        VMM_PAGE_PRESENT;
    __asm__ volatile ("invlpg (%0)" : : "r"(va) : "memory");
    return true;
}
bool vmm_unmap_page(uint64_t va) {
    if (!initialized || (va & 0xFFFULL) || !is_canonical(va)) return false;
    uint64_t *pte;
    if (!walk(va, false, &pte) || !(*pte & VMM_PAGE_PRESENT)) return false;
    *pte = 0;
    __asm__ volatile ("invlpg (%0)" : : "r"(va) : "memory");
    return true;
}
bool vmm_translate(uint64_t va, uint64_t *pa) {
    if (!initialized || pa == 0 || !is_canonical(va)) return false;
    uint64_t *pte;
    if (!walk(va, false, &pte) || !(*pte & VMM_PAGE_PRESENT)) return false;
    *pa = (*pte & PAGE_ADDRESS_MASK) | (va & 0xFFFULL);
    return true;
}
