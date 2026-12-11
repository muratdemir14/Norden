#include "include/apic.h"
#define IA32_APIC_BASE_MSR 0x1B
#define IA32_APIC_BASE_ENABLE (1ULL << 11)
#define IA32_APIC_BASE_X2 (1ULL << 10)
#define APIC_REG_ID 0x020
#define APIC_REG_TPR 0x080
#define APIC_REG_EOI 0x0B0
#define APIC_REG_SVR 0x0F0
#define APIC_REG_LVT_TIMER 0x320
#define APIC_REG_LVT_THERMAL 0x330
#define APIC_REG_LVT_PERF 0x340
#define APIC_REG_LVT_LINT0 0x350
#define APIC_REG_LVT_LINT1 0x360
#define APIC_REG_LVT_ERROR 0x370
#define APIC_REG_TIMER_INITIAL 0x380
#define APIC_REG_TIMER_CURRENT 0x390
#define APIC_REG_TIMER_DIVIDE 0x3E0
#define APIC_SPURIOUS_VECTOR 0xFF
#define APIC_TIMER_PERIODIC (1U << 17)
#define APIC_LVT_MASKED (1U << 16)
#define APIC_LINT0_EXTINT (7U << 8)
#define APIC_TIMER_DIVIDE_BY_16 0x3U

static volatile uint32_t *lapic;
static bool enabled;

static inline uint64_t rdmsr(uint32_t msr) {
    uint32_t low, high;
    __asm__ volatile ("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32) | low;
}
static inline void wrmsr(uint32_t msr, uint64_t value) {
    __asm__ volatile ("wrmsr" : : "c"(msr), "a"((uint32_t)value), "d"((uint32_t)(value >> 32)));
}
static inline uint32_t lapic_read(uint32_t reg) { return lapic[reg / 4]; }
static inline void lapic_write(uint32_t reg, uint32_t value) {
    lapic[reg / 4] = value;
    (void)lapic_read(APIC_REG_ID);
}

bool lapic_init(uint64_t hhdm, uint64_t madt_address) {
    enabled = false;
    lapic = 0;
    uint32_t feature_edx;
    __asm__ volatile ("cpuid" : "=d"(feature_edx) : "a"(1), "c"(0) : "rbx");
    if ((feature_edx & (1U << 9)) == 0) return false;

    uint64_t base = rdmsr(IA32_APIC_BASE_MSR);
    if (base & IA32_APIC_BASE_X2) return false;
    uint64_t physical = base & 0x000FFFFFFFFFF000ULL;
    if (!physical) physical = madt_address;
    if (!physical || (madt_address && physical != madt_address) || physical > UINT64_MAX - hhdm) return false;

    wrmsr(IA32_APIC_BASE_MSR, (base & ~0x000FFFFFFFFFF000ULL) | physical | IA32_APIC_BASE_ENABLE);
    lapic = (volatile uint32_t *)(uintptr_t)(hhdm + physical);
    lapic_write(APIC_REG_TPR, 0);
    lapic_write(APIC_REG_LVT_TIMER, APIC_LVT_MASKED);
    lapic_write(APIC_REG_TIMER_INITIAL, 0);
    lapic_write(APIC_REG_LVT_THERMAL, APIC_LVT_MASKED);
    lapic_write(APIC_REG_LVT_PERF, APIC_LVT_MASKED);
    lapic_write(APIC_REG_LVT_LINT0, APIC_LVT_MASKED);
    lapic_write(APIC_REG_LVT_LINT1, APIC_LVT_MASKED);
    lapic_write(APIC_REG_LVT_ERROR, APIC_LVT_MASKED);
    lapic_write(APIC_REG_SVR, (1U << 8) | APIC_SPURIOUS_VECTOR);
    enabled = (lapic_read(APIC_REG_SVR) & (1U << 8)) != 0;
    return enabled;
}

bool lapic_is_enabled(void) { return enabled; }
uint32_t lapic_id(void) { return enabled ? (lapic_read(APIC_REG_ID) >> 24) : 0xFFFFFFFFU; }

/*
 * Temporarily route the legacy PIC timer through LINT0 in ExtINT mode.
 * The PIT remains the reference clock while the masked APIC timer counts down.
 */
bool lapic_timer_calibration_begin(void) {
    if (!enabled) return false;
    lapic_write(APIC_REG_LVT_TIMER, APIC_LVT_MASKED);
    lapic_write(APIC_REG_TIMER_DIVIDE, APIC_TIMER_DIVIDE_BY_16);
    lapic_write(APIC_REG_TIMER_INITIAL, 0);
    lapic_write(APIC_REG_LVT_LINT0, APIC_LINT0_EXTINT);
    lapic_write(APIC_REG_TIMER_INITIAL, 0xFFFFFFFFU);
    return lapic_read(APIC_REG_TIMER_CURRENT) != 0;
}

/* Returns the APIC timer count for one 10 ms PIT interval, or zero on failure. */
uint32_t lapic_timer_calibration_finish(uint64_t pit_ticks) {
    if (!enabled || pit_ticks == 0) return 0;
    uint32_t current = lapic_read(APIC_REG_TIMER_CURRENT);
    lapic_write(APIC_REG_TIMER_INITIAL, 0);
    lapic_write(APIC_REG_LVT_TIMER, APIC_LVT_MASKED);
    lapic_write(APIC_REG_LVT_LINT0, APIC_LVT_MASKED);

    uint64_t elapsed = 0xFFFFFFFFULL - current;
    uint64_t per_tick = (elapsed + (pit_ticks / 2U)) / pit_ticks;
    if (per_tick == 0 || per_tick > 0xFFFFFFFFULL) return 0;
    return (uint32_t)per_tick;
}

bool lapic_timer_start(uint8_t vector, uint32_t initial_count) {
    if (!enabled || vector < 32 || vector == APIC_SPURIOUS_VECTOR || initial_count == 0) return false;
    lapic_write(APIC_REG_TIMER_DIVIDE, APIC_TIMER_DIVIDE_BY_16);
    lapic_write(APIC_REG_LVT_TIMER, (uint32_t)vector | APIC_TIMER_PERIODIC);
    lapic_write(APIC_REG_TIMER_INITIAL, initial_count);
    return true;
}

void lapic_timer_stop(void) {
    if (!enabled) return;
    lapic_write(APIC_REG_LVT_TIMER, APIC_LVT_MASKED);
    lapic_write(APIC_REG_TIMER_INITIAL, 0);
}

void lapic_eoi(void) {
    if (enabled) lapic_write(APIC_REG_EOI, 0);
}
