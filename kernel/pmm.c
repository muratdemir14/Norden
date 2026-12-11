#include "include/pmm.h"

#define PMM_MIN_MANAGED_ADDRESS 0x100000ULL
#define PMM_PAGE_SHIFT 12U

static uint8_t *usable_bitmap;
static uint8_t *used_bitmap;
static uint64_t bitmap_physical;
static uint64_t bitmap_reserved_pages;
static uint64_t max_page_count;
static uint64_t total_pages;
static uint64_t free_page_count;
static bool initialized;

static uint64_t align_up_page(uint64_t value) {
    if (value > UINT64_MAX - (PMM_PAGE_SIZE - 1)) return 0;
    return (value + PMM_PAGE_SIZE - 1) & ~(PMM_PAGE_SIZE - 1);
}

static bool bit_get(const uint8_t *bitmap, uint64_t index) {
    return (bitmap[index >> 3] & (uint8_t)(1U << (index & 7U))) != 0;
}

static void bit_set(uint8_t *bitmap, uint64_t index) {
    bitmap[index >> 3] |= (uint8_t)(1U << (index & 7U));
}

static void bit_clear(uint8_t *bitmap, uint64_t index) {
    bitmap[index >> 3] &= (uint8_t)~(1U << (index & 7U));
}

bool pmm_init(const struct limine_memmap_response *memmap, uint64_t hhdm_offset) {
    if (initialized || memmap == 0 || memmap->entries == 0 ||
        memmap->entry_count == 0 || hhdm_offset == 0) {
        return false;
    }

    uint64_t highest_address = 0;
    for (uint64_t i = 0; i < memmap->entry_count; ++i) {
        const struct limine_memmap_entry *entry = memmap->entries[i];
        if (entry == 0 || entry->length > UINT64_MAX - entry->base) return false;
        const uint64_t end = entry->base + entry->length;
        if (end > highest_address) highest_address = end;
    }

    max_page_count = highest_address / PMM_PAGE_SIZE;
    if (max_page_count <= (PMM_MIN_MANAGED_ADDRESS / PMM_PAGE_SIZE)) return false;

    const uint64_t bitmap_bytes = (max_page_count + 7ULL) / 8ULL;
    if (bitmap_bytes > (UINT64_MAX / 2ULL)) return false;
    const uint64_t metadata_bytes = bitmap_bytes * 2ULL;
    const uint64_t metadata_pages =
        (metadata_bytes + PMM_PAGE_SIZE - 1ULL) / PMM_PAGE_SIZE;
    if (metadata_pages == 0 || metadata_pages > UINT64_MAX / PMM_PAGE_SIZE) return false;
    const uint64_t metadata_size = metadata_pages * PMM_PAGE_SIZE;

    bool found_region = false;
    for (uint64_t i = 0; i < memmap->entry_count; ++i) {
        const struct limine_memmap_entry *entry = memmap->entries[i];
        if (entry->type != LIMINE_MEMMAP_USABLE ||
            entry->base < PMM_MIN_MANAGED_ADDRESS ||
            entry->length < metadata_size) {
            continue;
        }
        if (entry->base > UINT64_MAX - hhdm_offset) continue;
        bitmap_physical = entry->base;
        found_region = true;
        break;
    }
    if (!found_region) return false;

    uint8_t *metadata = (uint8_t *)(uintptr_t)(hhdm_offset + bitmap_physical);
    usable_bitmap = metadata;
    used_bitmap = metadata + bitmap_bytes;

    for (uint64_t i = 0; i < bitmap_bytes; ++i) {
        usable_bitmap[i] = 0;
        used_bitmap[i] = 0xFF;
    }

    for (uint64_t i = 0; i < memmap->entry_count; ++i) {
        const struct limine_memmap_entry *entry = memmap->entries[i];
        if (entry->type != LIMINE_MEMMAP_USABLE || entry->length == 0) continue;

        const uint64_t start = align_up_page(entry->base);
        if (start == 0 || entry->base + entry->length < start) continue;
        const uint64_t end = (entry->base + entry->length) & ~(PMM_PAGE_SIZE - 1ULL);
        if (end <= start) continue;

        uint64_t first_page = start >> PMM_PAGE_SHIFT;
        const uint64_t end_page = end >> PMM_PAGE_SHIFT;
        if (first_page < (PMM_MIN_MANAGED_ADDRESS >> PMM_PAGE_SHIFT))
            first_page = PMM_MIN_MANAGED_ADDRESS >> PMM_PAGE_SHIFT;

        for (uint64_t page = first_page; page < end_page && page < max_page_count; ++page) {
            if (page >= (bitmap_physical >> PMM_PAGE_SHIFT) &&
                page < ((bitmap_physical >> PMM_PAGE_SHIFT) + metadata_pages)) {
                continue;
            }
            bit_set(usable_bitmap, page);
            bit_clear(used_bitmap, page);
            ++total_pages;
            ++free_page_count;
        }
    }

    bitmap_reserved_pages = metadata_pages;
    for (uint64_t page = bitmap_physical >> PMM_PAGE_SHIFT;
         page < (bitmap_physical >> PMM_PAGE_SHIFT) + bitmap_reserved_pages;
         ++page) {
        bit_set(used_bitmap, page);
    }

    if (free_page_count == 0) return false;
    initialized = true;
    return true;
}

uint64_t pmm_alloc_page(void) {
    if (!initialized || free_page_count == 0) return 0;

    for (uint64_t page = PMM_MIN_MANAGED_ADDRESS >> PMM_PAGE_SHIFT;
         page < max_page_count; ++page) {
        if (bit_get(usable_bitmap, page) && !bit_get(used_bitmap, page)) {
            bit_set(used_bitmap, page);
            --free_page_count;
            return page << PMM_PAGE_SHIFT;
        }
    }
    return 0;
}

bool pmm_free_page(uint64_t physical_address) {
    if (!initialized || physical_address == 0 ||
        (physical_address & (PMM_PAGE_SIZE - 1ULL)) != 0) {
        return false;
    }

    const uint64_t page = physical_address >> PMM_PAGE_SHIFT;
    if (page >= max_page_count || !bit_get(usable_bitmap, page) ||
        !bit_get(used_bitmap, page)) {
        return false;
    }

    bit_clear(used_bitmap, page);
    ++free_page_count;
    return true;
}

uint64_t pmm_total_pages(void) {
    return total_pages;
}

uint64_t pmm_free_pages(void) {
    return free_page_count;
}
