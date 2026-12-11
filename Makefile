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

$(BUILD)/main.o: kernel/main.c kernel/include/limine.h kernel/include/pmm.h kernel/include/vmm.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/pmm.o: kernel/pmm.c kernel/include/pmm.h kernel/include/limine.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/vmm.o: kernel/vmm.c kernel/include/vmm.h kernel/include/pmm.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/entry.o: kernel/arch/x86_64/entry.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/norden.elf: $(BUILD)/entry.o $(BUILD)/main.o $(BUILD)/pmm.o $(BUILD)/vmm.o linker.ld
	$(LD) $(LDFLAGS) -o $@ $(BUILD)/entry.o $(BUILD)/main.o $(BUILD)/pmm.o $(BUILD)/vmm.o

clean:
	rm -rf $(BUILD)
