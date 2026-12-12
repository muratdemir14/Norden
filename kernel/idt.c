#include "include/idt.h"
#include <stddef.h>

struct __attribute__((packed)) idt_entry {
    uint16_t offset_low, selector;
    uint8_t ist, attributes;
    uint16_t offset_mid;
    uint32_t offset_high, reserved;
};
struct __attribute__((packed)) idt_pointer { uint16_t limit; uint64_t base; };

static struct idt_entry idt[256] __attribute__((aligned(16)));
extern void idt_load(const struct idt_pointer *);

#define DECL_ISR(n) extern void isr##n(void)
DECL_ISR(0); DECL_ISR(1); DECL_ISR(2); DECL_ISR(3); DECL_ISR(4); DECL_ISR(5);
DECL_ISR(6); DECL_ISR(7); DECL_ISR(8); DECL_ISR(9); DECL_ISR(10); DECL_ISR(11);
DECL_ISR(12); DECL_ISR(13); DECL_ISR(14); DECL_ISR(15); DECL_ISR(16); DECL_ISR(17);
DECL_ISR(18); DECL_ISR(19); DECL_ISR(20); DECL_ISR(21); DECL_ISR(22); DECL_ISR(23);
DECL_ISR(24); DECL_ISR(25); DECL_ISR(26); DECL_ISR(27); DECL_ISR(28); DECL_ISR(29);
DECL_ISR(30); DECL_ISR(31);

#define DECL_IRQ(n) extern void irq##n(void)
DECL_IRQ(0); DECL_IRQ(1); DECL_IRQ(2); DECL_IRQ(3);
DECL_IRQ(4); DECL_IRQ(5); DECL_IRQ(6); DECL_IRQ(7);
DECL_IRQ(8); DECL_IRQ(9); DECL_IRQ(10); DECL_IRQ(11);
DECL_IRQ(12); DECL_IRQ(13); DECL_IRQ(14); DECL_IRQ(15);
extern void irq255(void);
extern void irq_apic_timer(void);

static void idt_set(uint8_t vector, void (*handler)(void)) {
    const uint64_t address = (uint64_t)(uintptr_t)handler;
    idt[vector].offset_low = (uint16_t)address;
    idt[vector].selector = 0x08;
    idt[vector].ist = 0;
    idt[vector].attributes = 0x8E;
    idt[vector].offset_mid = (uint16_t)(address >> 16);
    idt[vector].offset_high = (uint32_t)(address >> 32);
    idt[vector].reserved = 0;
}

void idt_init(void) {
    void (*const exception_handlers[32])(void) = {
        isr0,isr1,isr2,isr3,isr4,isr5,isr6,isr7,isr8,isr9,isr10,isr11,
        isr12,isr13,isr14,isr15,isr16,isr17,isr18,isr19,isr20,isr21,
        isr22,isr23,isr24,isr25,isr26,isr27,isr28,isr29,isr30,isr31
    };
    void (*const irq_handlers[16])(void) = {
        irq0,irq1,irq2,irq3,irq4,irq5,irq6,irq7,
        irq8,irq9,irq10,irq11,irq12,irq13,irq14,irq15
    };

    for (uint16_t i = 0; i < 256; ++i) {
        idt[i].offset_low = 0;
        idt[i].selector = 0;
        idt[i].ist = 0;
        idt[i].attributes = 0;
        idt[i].offset_mid = 0;
        idt[i].offset_high = 0;
        idt[i].reserved = 0;
    }

    for (uint8_t i = 0; i < 32; ++i) {
        idt_set(i, exception_handlers[i]);
    }
    for (uint8_t i = 0; i < 16; ++i) {
        idt_set((uint8_t)(32 + i), irq_handlers[i]);
    }
    idt_set(48, irq_apic_timer);

    const struct idt_pointer pointer = {
        .limit = (uint16_t)(sizeof(idt) - 1),
        .base = (uint64_t)(uintptr_t)idt
    };
    idt_load(&pointer);
}

static void exception_serial_hex(uint64_t value) {
    static const char digits[] = "0123456789ABCDEF";
    for (int shift=60; shift>=0; shift-=4) {
        uint8_t ch=(uint8_t)digits[(value >> shift) & 0xFULL];
        __asm__ volatile ("outb %0, %1" : : "a"(ch), "Nd"((uint16_t)0x3F8));
    }
}
void exception_dispatch(uint64_t vector, uint64_t error_code) {
    const char prefix[] = "\\n[NORDEN] CPU_EXCEPTION vector=0x";
    for (size_t i=0;i<sizeof(prefix)-1;++i)
        __asm__ volatile ("outb %0, %1" : : "a"((uint8_t)prefix[i]), "Nd"((uint16_t)0x3F8));
    exception_serial_hex(vector);
    const char middle[] = " error=0x";
    for (size_t i=0;i<sizeof(middle)-1;++i)
        __asm__ volatile ("outb %0, %1" : : "a"((uint8_t)middle[i]), "Nd"((uint16_t)0x3F8));
    exception_serial_hex(error_code);
    __asm__ volatile ("outb %0, %1" : : "a"((uint8_t)'\\n'), "Nd"((uint16_t)0x3F8));
    for (;;) __asm__ volatile ("cli; hlt");
}
