#include "include/irq.h"
#include "include/apic.h"
#include "include/scheduler.h"

#define PIC1_COMMAND 0x20
#define PIC1_DATA    0x21
#define PIC2_COMMAND 0xA0
#define PIC2_DATA    0xA1
#define PIC_EOI      0x20
#define PIT_CHANNEL0 0x40
#define PIT_COMMAND  0x43
#define PIT_INPUT_HZ 1193182U
#define PIT_FREQUENCY 100U
#define NORDEN_TICK_MS 10U

static irq_handler_t irq_handlers[16];
static volatile uint64_t timer_ticks;
static volatile uint64_t apic_timer_ticks;

static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}
static inline void io_wait(void) { outb(0x80, 0); }

static void pic_remap(void) {
    const uint8_t master_mask = 0xFF;
    const uint8_t slave_mask = 0xFF;
    outb(PIC1_COMMAND, 0x11); io_wait();
    outb(PIC2_COMMAND, 0x11); io_wait();
    outb(PIC1_DATA, 0x20); io_wait();
    outb(PIC2_DATA, 0x28); io_wait();
    outb(PIC1_DATA, 0x04); io_wait();
    outb(PIC2_DATA, 0x02); io_wait();
    outb(PIC1_DATA, 0x01); io_wait();
    outb(PIC2_DATA, 0x01); io_wait();
    outb(PIC1_DATA, master_mask);
    outb(PIC2_DATA, slave_mask);
}

static void pic_set_masks(uint8_t master_mask, uint8_t slave_mask) {
    outb(PIC1_DATA, master_mask);
    outb(PIC2_DATA, slave_mask);
}
static void pic_send_eoi(uint8_t irq) {
    if (irq >= 8) outb(PIC2_COMMAND, PIC_EOI);
    outb(PIC1_COMMAND, PIC_EOI);
}
static void pit_init(uint32_t frequency) {
    uint32_t divisor = PIT_INPUT_HZ / frequency;
    if (divisor == 0) divisor = 1;
    if (divisor > 0xFFFFU) divisor = 0xFFFFU;
    outb(PIT_COMMAND, 0x36);
    outb(PIT_CHANNEL0, (uint8_t)(divisor & 0xFF));
    outb(PIT_CHANNEL0, (uint8_t)((divisor >> 8) & 0xFF));
}
static void timer_irq_handler(void) { ++timer_ticks; }

void irq_register_handler(uint8_t irq, irq_handler_t handler) {
    if (irq < 16) irq_handlers[irq] = handler;
}
uint64_t irq_timer_ticks(void) { return timer_ticks; }
uint64_t irq_apic_timer_ticks(void) { return apic_timer_ticks; }
uint64_t norden_uptime_ms(void) { return apic_timer_ticks * NORDEN_TICK_MS; }

void norden_sleep(uint64_t milliseconds) {
    const uint64_t start = norden_uptime_ms();
    while ((uint64_t)(norden_uptime_ms() - start) < milliseconds) {
        __asm__ volatile ("sti; hlt" : : : "memory");
    }
}

uint64_t *irq_dispatch(uint64_t vector, uint64_t *interrupt_frame) {
    if (vector == 48) {
        ++apic_timer_ticks;
        lapic_eoi();
        return scheduler_on_timer(interrupt_frame);
    }
    if (vector < 32 || vector > 47) return interrupt_frame;

    const uint8_t irq = (uint8_t)(vector - 32);
    irq_handler_t handler = irq_handlers[irq];
    if (handler != 0) handler();
    pic_send_eoi(irq);
    /* ExtINT-delivered PIC interrupts also need a Local APIC EOI. */
    if (lapic_is_enabled()) lapic_eoi();
    return interrupt_frame;
}

void irq_init(void) {
    __asm__ volatile ("cli" : : : "memory");
    for (uint8_t i = 0; i < 16; ++i) irq_handlers[i] = 0;
    timer_ticks = 0;
    apic_timer_ticks = 0;
    pic_remap();
    irq_register_handler(0, timer_irq_handler);
    pit_init(PIT_FREQUENCY);
    /* Enable only IRQ0. Keep every other legacy IRQ masked for now. */
    pic_set_masks(0xFE, 0xFF);
    __asm__ volatile ("sti" : : : "memory");
}
