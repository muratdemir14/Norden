#include "include/apic.h"
#define IA32_APIC_BASE_MSR 0x1B
#define IA32_APIC_BASE_ENABLE (1ULL << 11)
#define IA32_APIC_BASE_X2 (1ULL << 10)
#define APIC_REG_ID 0x020
#define APIC_REG_TPR 0x080
#define APIC_REG_SVR 0x0F0
#define APIC_REG_LVT_TIMER 0x320
#define APIC_REG_LVT_THERMAL 0x330
#define APIC_REG_LVT_PERF 0x340
#define APIC_REG_LVT_LINT0 0x350
#define APIC_REG_LVT_LINT1 0x360
#define APIC_REG_LVT_ERROR 0x370
#define APIC_SPURIOUS_VECTOR 0xFF
static volatile uint32_t *lapic;
static bool enabled;
static inline uint64_t rdmsr(uint32_t msr) {
    uint32_t low, high; __asm__ volatile ("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32) | low;
}
static inline void wrmsr(uint32_t msr, uint64_t value) {
    __asm__ volatile ("wrmsr" : : "c"(msr), "a"((uint32_t)value), "d"((uint32_t)(value >> 32)));
}
static inline uint32_t lapic_read(uint32_t reg) { return lapic[reg / 4]; }
static inline void lapic_write(uint32_t reg, uint32_t value) { lapic[reg / 4] = value; (void)lapic_read(APIC_REG_ID); }
bool lapic_init(uint64_t hhdm, uint64_t madt_address) {
    enabled = false; lapic = 0;
    uint32_t eax, ebx, ecx, edx;
    __asm__ volatile ("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(1), "c"(0));
    if ((edx & (1U << 9)) == 0) return false;
    uint64_t base = rdmsr(IA32_APIC_BASE_MSR);
    if (base & IA32_APIC_BASE_X2) return false;
    uint64_t physical = base & 0x000FFFFFFFFFF000ULL;
    if (!physical) physical = madt_address;
    if (!physical || (madt_address && physical != madt_address) || physical > UINT64_MAX - hhdm) return false;
    wrmsr(IA32_APIC_BASE_MSR, (base & ~0x000FFFFFFFFFF000ULL) | physical | IA32_APIC_BASE_ENABLE);
    lapic = (volatile uint32_t *)(uintptr_t)(hhdm + physical);
    lapic_write(APIC_REG_TPR, 0);
    lapic_write(APIC_REG_LVT_TIMER, 1U << 16);
    lapic_write(APIC_REG_LVT_THERMAL, 1U << 16);
    lapic_write(APIC_REG_LVT_PERF, 1U << 16);
    lapic_write(APIC_REG_LVT_LINT0, 1U << 16);
    lapic_write(APIC_REG_LVT_LINT1, 1U << 16);
    lapic_write(APIC_REG_LVT_ERROR, 1U << 16);
    lapic_write(APIC_REG_SVR, (1U << 8) | APIC_SPURIOUS_VECTOR);
    enabled = (lapic_read(APIC_REG_SVR) & (1U << 8)) != 0;
    return enabled;
}
bool lapic_is_enabled(void) { return enabled; }
uint32_t lapic_id(void) { return enabled ? (lapic_read(APIC_REG_ID) >> 24) : 0xFFFFFFFFU; }
