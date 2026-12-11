#include "include/gdt.h"
#include <stdint.h>
struct __attribute__((packed)) gdt_pointer { uint16_t limit; uint64_t base; };
static uint64_t gdt[3] __attribute__((aligned(16))) = {
    0x0000000000000000ULL,
    0x00AF9A000000FFFFULL,
    0x00CF92000000FFFFULL
};
extern void gdt_load(const struct gdt_pointer *pointer);
void gdt_init(void) {
    const struct gdt_pointer pointer = {
        .limit = (uint16_t)(sizeof(gdt) - 1),
        .base = (uint64_t)(uintptr_t)gdt
    };
    gdt_load(&pointer);
}
