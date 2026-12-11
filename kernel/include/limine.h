#ifndef NORDEN_LIMINE_H
#define NORDEN_LIMINE_H

#include <stdint.h>

#define LIMINE_COMMON_MAGIC 0xc7b1dd30df4c8b88ULL, 0x0a82e883a194f07bULL
#define LIMINE_BASE_REVISION_MAGIC 0xf9562b2d5c95a6c8ULL
#define LIMINE_BASE_REVISION(major, minor, patch) \
    __attribute__((used, section(".limine_requests"))) \
    volatile uint64_t limine_base_revision[3] = { \
        LIMINE_BASE_REVISION_MAGIC, (major), (minor) \
    }
#define LIMINE_BASE_REVISION_SUPPORTED \
    (limine_base_revision[0] == LIMINE_BASE_REVISION_MAGIC)

#define LIMINE_REQUESTS_START_MARKER \
    __attribute__((used, section(".limine_requests_start"))) \
    static volatile uint64_t limine_requests_start_marker[4] = { \
        0xf6b8f4b39de7d1aeULL, 0xfab91a6940fcb9cfULL, \
        0x785c6ed015d3e316ULL, 0x181e920a7852b9d9ULL }

#define LIMINE_REQUESTS_END_MARKER \
    __attribute__((used, section(".limine_requests_end"))) \
    static volatile uint64_t limine_requests_end_marker[2] = { \
        0xadc0e0531bb10d03ULL, 0x9572709f31764c62ULL }

#define LIMINE_FRAMEBUFFER_REQUEST_ID \
    0x9d5827dcd881dd75ULL, 0xa3148604f6fab11bULL

#define LIMINE_MEMMAP_REQUEST_ID \
    0x67cf3d9d378a806fULL, 0xe304acdfc50c3c62ULL

#define LIMINE_HHDM_REQUEST_ID \
    0x48dcf1cb8ad2b852ULL, 0x63984e959a98244bULL

#define LIMINE_MEMMAP_USABLE 0

struct limine_framebuffer {
    uint64_t address;
    uint64_t width;
    uint64_t height;
    uint64_t pitch;
    uint16_t bpp;
    uint8_t memory_model;
    uint8_t red_mask_size;
    uint8_t red_mask_shift;
    uint8_t green_mask_size;
    uint8_t green_mask_shift;
    uint8_t blue_mask_size;
    uint8_t blue_mask_shift;
    uint8_t unused[7];
    uint64_t edid_size;
    void *edid;
    uint64_t mode_count;
    void **modes;
};

struct limine_framebuffer_response {
    uint64_t revision;
    uint64_t framebuffer_count;
    struct limine_framebuffer **framebuffers;
};

struct limine_framebuffer_request {
    uint64_t id[4];
    uint64_t revision;
    struct limine_framebuffer_response *response;
};

struct limine_memmap_entry {
    uint64_t base;
    uint64_t length;
    uint64_t type;
};

struct limine_memmap_response {
    uint64_t revision;
    uint64_t entry_count;
    struct limine_memmap_entry **entries;
};

struct limine_memmap_request {
    uint64_t id[4];
    uint64_t revision;
    struct limine_memmap_response *response;
};

struct limine_hhdm_response {
    uint64_t revision;
    uint64_t offset;
};

struct limine_hhdm_request {
    uint64_t id[4];
    uint64_t revision;
    struct limine_hhdm_response *response;
};

#endif
