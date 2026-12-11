#ifndef NORDEN_PMM_H
#define NORDEN_PMM_H

#include <stdbool.h>
#include <stdint.h>
#include "limine.h"

#define PMM_PAGE_SIZE 4096ULL

/* Physical address of an allocated 4 KiB page; zero means failure. */
bool pmm_init(const struct limine_memmap_response *memmap, uint64_t hhdm_offset);
uint64_t pmm_alloc_page(void);
bool pmm_free_page(uint64_t physical_address);
uint64_t pmm_total_pages(void);
uint64_t pmm_free_pages(void);

#endif
