.PHONY: run debug
debug: QEMU_EXTRA = $(QEMU_DEBUG)
run debug: kernel8.img
	qemu-system-aarch64 -M raspi3b -kernel kernel8.img -serial stdio -display none $(QEMU_EXTRA)

# kernel.c includes kprintf.c and uart.h directly.
kernel8.elf : boot.S kernel.c kprintf.c uart.h linker.ld Makefile
	aarch64-linux-gnu-gcc -Wall -O0 -g -ffreestanding -nostdlib -nostartfiles -mgeneral-regs-only -fno-pic -no-pie -T linker.ld boot.S kernel.c -Wl,--build-id=none -o kernel8.elf
kernel8.img: kernel8.elf
	aarch64-linux-gnu-objcopy -O binary kernel8.elf kernel8.img

# The SD lab has its own sources and build rules. Keep "make run" above.
.PHONY: sd sd-run sd-help
sd:
	$(MAKE) -C sd-lab all

sd-run:
	$(MAKE) -C sd-lab run

sd-help:
	$(MAKE) -C sd-lab help

DEBUG_ELF := kernel8.elf
include debug.mk
