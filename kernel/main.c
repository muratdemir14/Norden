#include <stdint.h>
#include "include/limine.h"
#include "include/pmm.h"
#include "include/vmm.h"
#include "include/gdt.h"
#include "include/idt.h"
#include "include/irq.h"
#include "include/acpi.h"
#include "include/apic.h"
#include "include/scheduler.h"

LIMINE_REQUESTS_START_MARKER;
LIMINE_BASE_REVISION(3, 0, 0);
__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = { LIMINE_COMMON_MAGIC, LIMINE_FRAMEBUFFER_REQUEST_ID }, .revision = 0, .response = 0
};
__attribute__((used, section(".limine_requests")))
static volatile struct limine_memmap_request memmap_request = {
    .id = { LIMINE_COMMON_MAGIC, LIMINE_MEMMAP_REQUEST_ID }, .revision = 0, .response = 0
};
__attribute__((used, section(".limine_requests")))
static volatile struct limine_hhdm_request hhdm_request = {
    .id = { LIMINE_COMMON_MAGIC, LIMINE_HHDM_REQUEST_ID }, .revision = 0, .response = 0
};
__attribute__((used, section(".limine_requests")))
static volatile struct limine_rsdp_request rsdp_request = {
    .id = { LIMINE_COMMON_MAGIC, LIMINE_RSDP_REQUEST_ID }, .revision = 0, .response = 0
};
LIMINE_REQUESTS_END_MARKER;

static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}
static void serial_init(void) {
    outb(0x3F8+1,0); outb(0x3F8+3,0x80); outb(0x3F8+0,0x03); outb(0x3F8+1,0);
    outb(0x3F8+3,0x03); outb(0x3F8+2,0xC7); outb(0x3F8+4,0x0B);
}
static void serial_putc(char c) {
    for (uint32_t i=0;i<1000000;++i) {
        uint8_t status;
        __asm__ volatile ("inb %w1, %0":"=a"(status):"dN"(0x3FD));
        if(status&0x20){outb(0x3F8,(uint8_t)c);return;}
    }
}
static void serial_write(const char *s) {
    while(*s){if(*s=='\n')serial_putc(*s);else serial_putc(*s);++s;}
}
static void serial_write_u32(uint32_t value) {
    char digits[11];
    uint32_t count = 0;
    if (value == 0) { serial_putc('0'); return; }
    while (value && count < sizeof(digits)) {
        digits[count++] = (char)('0' + (value % 10U));
        value /= 10U;
    }
    while (count) serial_putc(digits[--count]);
}

static volatile uint64_t scheduler_test_a;
static volatile uint64_t scheduler_test_b;
static void scheduler_test_task_a(void) {
    scheduler_test_a = 1;
    while (scheduler_test_b == 0) __asm__ volatile ("pause");
    scheduler_test_a = 2;
}
static void scheduler_test_task_b(void) {
    scheduler_test_b = 1;
    while (scheduler_test_a == 0) __asm__ volatile ("pause");
    scheduler_test_b = 2;
}

__attribute__((noreturn)) void kernel_main(void) {
    serial_init();
    serial_write("\n[NORDEN] Kernel entry reached.\n");
    gdt_init();
    serial_write("[NORDEN] GDT loaded.\n");
    idt_init();
    serial_write("[NORDEN] IDT loaded (CPU exceptions 0-31).\n[NORDEN] IDT_SMOKE_TEST_OK\n");
    if (LIMINE_BASE_REVISION_SUPPORTED) serial_write("[NORDEN] Limine base revision request accepted.\n");
    else serial_write("[NORDEN] WARNING: Limine base revision not accepted.\n");
    if (framebuffer_request.response && framebuffer_request.response->framebuffer_count>0) serial_write("[NORDEN] Framebuffer response received.\n");
    else serial_write("[NORDEN] No framebuffer response.\n");
    if (memmap_request.response) serial_write("[NORDEN] Memory map response received.\n");
    else serial_write("[NORDEN] No memory map response.\n");
    if (hhdm_request.response) serial_write("[NORDEN] HHDM response received.\n");
    else serial_write("[NORDEN] No HHDM response.\n");

    if (memmap_request.response && hhdm_request.response && pmm_init(memmap_request.response,hhdm_request.response->offset)) {
        serial_write("[NORDEN] PMM initialized (4 KiB pages).\n");
        uint64_t first=pmm_alloc_page(), second=pmm_alloc_page();
        if(first && second && first!=second && !(first&0xFFFULL) && !(second&0xFFFULL) && pmm_free_page(first)) {
            uint64_t reused=pmm_alloc_page();
            if(reused==first && pmm_free_page(reused) && pmm_free_page(second))
                serial_write("[NORDEN] PMM allocation/free test passed.\n[NORDEN] PMM_SMOKE_TEST_OK\n");
            else serial_write("[NORDEN] PMM allocation/free test FAILED.\n");
        } else serial_write("[NORDEN] PMM allocation test FAILED.\n");
    } else serial_write("[NORDEN] PMM initialization FAILED.\n");

    if (hhdm_request.response && vmm_init(hhdm_request.response->offset)) {
        serial_write("[NORDEN] VMM initialized.\n");
        uint64_t test_physical=pmm_alloc_page(), test_virtual=0x0000004000000000ULL, translated=0;
        if(test_physical && vmm_map_page(test_virtual,test_physical,VMM_PAGE_WRITABLE) &&
           vmm_translate(test_virtual+0x123,&translated) && translated==test_physical+0x123 &&
           vmm_unmap_page(test_virtual) && !vmm_translate(test_virtual,&translated) && pmm_free_page(test_physical))
            serial_write("[NORDEN] VMM map/translate/unmap test passed.\n[NORDEN] VMM_SMOKE_TEST_OK\n");
        else serial_write("[NORDEN] VMM smoke test FAILED.\n");
    } else serial_write("[NORDEN] VMM initialization FAILED.\n");

    struct acpi_madt_info madt_info = {0};
    bool acpi_ok = rsdp_request.response && rsdp_request.response->address && hhdm_request.response &&
        acpi_madt_init(rsdp_request.response->address,hhdm_request.response->offset,&madt_info);
    if (acpi_ok) serial_write("[NORDEN] ACPI MADT parsed.\n[NORDEN] ACPI_MADT_SMOKE_TEST_OK\n");
    else serial_write("[NORDEN] ACPI MADT unavailable.\n");

    /* First verify the legacy PIC/PIT path before enabling the Local APIC. */
    irq_init();
    serial_write("[NORDEN] PIC remapped; PIT configured at 100 Hz.\n");
    while(irq_timer_ticks()<3) __asm__ volatile ("hlt");
    __asm__ volatile ("cli" : : : "memory");
    serial_write("[NORDEN] Timer IRQ delivered at least three ticks.\n[NORDEN] IRQ_TIMER_SMOKE_TEST_OK\n");

    uint32_t scheduler_timer_count = 0;
    if (acpi_ok && lapic_init(hhdm_request.response->offset,madt_info.local_apic_address)) {
        serial_write("[NORDEN] Local APIC enabled; spurious vector configured.\n[NORDEN] LOCAL_APIC_SMOKE_TEST_OK\n");

        if (lapic_timer_calibration_begin()) {
            const uint64_t pit_start = irq_timer_ticks();
            __asm__ volatile ("sti" : : : "memory");
            while ((irq_timer_ticks() - pit_start) < 10U) __asm__ volatile ("hlt");
            __asm__ volatile ("cli" : : : "memory");

            const uint64_t pit_elapsed = irq_timer_ticks() - pit_start;
            scheduler_timer_count = lapic_timer_calibration_finish(pit_elapsed);
            if (scheduler_timer_count != 0) {
                serial_write("[NORDEN] APIC timer calibrated against PIT (100 Hz). Count/10ms: ");
                serial_write_u32(scheduler_timer_count);
                serial_write("\n[NORDEN] LAPIC_TIMER_CALIBRATION_OK\n");

                const uint64_t apic_start = irq_apic_timer_ticks();
                if (lapic_timer_start(48, scheduler_timer_count)) {
                    __asm__ volatile ("sti" : : : "memory");
                    while ((irq_apic_timer_ticks() - apic_start) < 3U) __asm__ volatile ("hlt");
                    const uint64_t sleep_start = norden_uptime_ms();
                    norden_sleep(30U);
                    const uint64_t sleep_elapsed = norden_uptime_ms() - sleep_start;
                    __asm__ volatile ("cli" : : : "memory");
                    lapic_timer_stop();
                    if (sleep_elapsed >= 30U) {
                        serial_write("[NORDEN] Millisecond uptime and norden_sleep(30) test passed. Elapsed ms: ");
                        serial_write_u32((uint32_t)sleep_elapsed);
                        serial_write("\n[NORDEN] SYSTEM_TIME_SMOKE_TEST_OK\n");
                    } else {
                        serial_write("[NORDEN] System time test FAILED. Elapsed ms: ");
                        serial_write_u32((uint32_t)sleep_elapsed);
                        serial_write("\n");
                    }
                    serial_write("[NORDEN] LAPIC_TIMER_SMOKE_TEST_OK\n");
                } else serial_write("[NORDEN] Calibrated APIC timer start FAILED.\n");
            } else serial_write("[NORDEN] APIC timer calibration FAILED.\n");
        } else serial_write("[NORDEN] APIC timer calibration setup FAILED.\n");
    } else serial_write("[NORDEN] Local APIC unavailable; PIC/PIT test remains valid.\n");

    serial_write("[NORDEN] Starting preemptive scheduler test.\n");
    if (scheduler_timer_count != 0 &&
        lapic_timer_start(48, scheduler_timer_count)) {
        serial_write("[NORDEN] APIC timer armed for scheduler.\n");
        if (scheduler_init() &&
            scheduler_create_task(scheduler_test_task_a) &&
            scheduler_create_task(scheduler_test_task_b)) {
            serial_write("[NORDEN] Scheduler tasks created.\n");
            scheduler_run();
            lapic_timer_stop();
            serial_write("[NORDEN] Scheduler returned. IRQ count: ");
            serial_write_u32((uint32_t)scheduler_interrupt_count());
            serial_write(" Completed tasks: ");
            serial_write_u32((uint32_t)scheduler_completed_count());
            serial_write("\n");
            if (scheduler_test_a == 2 && scheduler_test_b == 2 &&
                scheduler_task_count() == 2 && scheduler_completed_count() == 2) {
                serial_write("[NORDEN] Timer-preemptive round-robin scheduler test passed.\n");
                serial_write("[NORDEN] PREEMPTIVE_SCHEDULER_SMOKE_TEST_OK\n");
            } else {
                serial_write("[NORDEN] Preemptive scheduler test FAILED.\n");
            }
        } else {
            lapic_timer_stop();
            serial_write("[NORDEN] Scheduler setup FAILED.\n");
        }
    } else {
        serial_write("[NORDEN] Preemptive scheduler unavailable: APIC timer not calibrated.\n");
    }

    serial_write("[NORDEN] BOOT_SMOKE_TEST_OK\n");
    for(;;) __asm__ volatile ("cli; hlt");
}
