BUILD := build
CC := clang
LD := ld.lld
TARGET := x86_64-unknown-elf
CFLAGS := --target=$(TARGET) -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding -fno-stack-protector -fno-pic -fno-pie -mno-red-zone -mcmodel=kernel -mno-mmx -mno-sse -mno-sse2 -I kernel
ASFLAGS := --target=$(TARGET) -ffreestanding -fno-pic -fno-pie -mno-red-zone
LDFLAGS := -T linker.ld -nostdlib -static

.PHONY: all clean
all: $(BUILD)/norden.elf

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/main.o: kernel/main.c kernel/include/limine.h kernel/include/pmm.h kernel/include/vmm.h kernel/include/gdt.h kernel/include/idt.h kernel/include/irq.h kernel/include/acpi.h kernel/include/apic.h kernel/include/scheduler.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/pmm.o: kernel/pmm.c kernel/include/pmm.h kernel/include/limine.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/vmm.o: kernel/vmm.c kernel/include/vmm.h kernel/include/pmm.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/gdt.o: kernel/gdt.c kernel/include/gdt.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/idt.o: kernel/idt.c kernel/include/idt.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/irq.o: kernel/irq.c kernel/include/irq.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/scheduler.o: kernel/scheduler.c kernel/include/scheduler.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/context.o: kernel/arch/x86_64/context.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/string.o: kernel/string.c | $(BUILD)
	$(CC) $(CFLAGS) -fno-builtin -c $< -o $@

$(BUILD)/acpi.o: kernel/acpi.c kernel/include/acpi.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/apic.o: kernel/apic.c kernel/include/apic.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/gdt_load.o: kernel/arch/x86_64/gdt_load.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/idt_stubs.o: kernel/arch/x86_64/idt_stubs.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/irq_stubs.o: kernel/arch/x86_64/irq_stubs.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/entry.o: kernel/arch/x86_64/entry.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/norden.elf: $(BUILD)/entry.o $(BUILD)/main.o $(BUILD)/pmm.o $(BUILD)/vmm.o $(BUILD)/gdt.o $(BUILD)/idt.o $(BUILD)/irq.o $(BUILD)/scheduler.o $(BUILD)/context.o $(BUILD)/string.o $(BUILD)/acpi.o $(BUILD)/apic.o $(BUILD)/gdt_load.o $(BUILD)/idt_stubs.o $(BUILD)/irq_stubs.o linker.ld
	$(LD) $(LDFLAGS) -o $@ $(BUILD)/entry.o $(BUILD)/main.o $(BUILD)/pmm.o $(BUILD)/vmm.o $(BUILD)/gdt.o $(BUILD)/idt.o $(BUILD)/irq.o $(BUILD)/scheduler.o $(BUILD)/context.o $(BUILD)/string.o $(BUILD)/acpi.o $(BUILD)/apic.o $(BUILD)/gdt_load.o $(BUILD)/idt_stubs.o $(BUILD)/irq_stubs.o

clean:
	rm -rf $(BUILD)
