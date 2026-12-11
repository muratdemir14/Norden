#ifndef NORDEN_VMM_H
#define NORDEN_VMM_H
#include <stdbool.h>
#include <stdint.h>
#include "pmm.h"
#define VMM_PAGE_SIZE PMM_PAGE_SIZE
#define VMM_PAGE_PRESENT (1ULL << 0)
#define VMM_PAGE_WRITABLE (1ULL << 1)
#define VMM_PAGE_USER (1ULL << 2)
#define VMM_PAGE_WRITE_THROUGH (1ULL << 3)
#define VMM_PAGE_CACHE_DISABLE (1ULL << 4)
#define VMM_PAGE_NO_EXECUTE (1ULL << 63)
bool vmm_init(uint64_t hhdm_offset);
bool vmm_map_page(uint64_t virtual_address, uint64_t physical_address, uint64_t flags);
bool vmm_unmap_page(uint64_t virtual_address);
bool vmm_translate(uint64_t virtual_address, uint64_t *physical_address);
uint64_t vmm_read_cr3(void);
#endif
