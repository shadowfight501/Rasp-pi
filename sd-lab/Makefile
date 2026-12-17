# Run "make help" here. See ../docs/Osher-ARM64-SD-Boot.md for the steps.
SHELL := /bin/bash
CROSS ?= aarch64-linux-gnu-
CC := $(CROSS)gcc
LD := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy
CFLAGS := -Wall -Wextra -O0 -g -ffreestanding -fno-builtin \
          -fno-stack-protector -fno-pic -fno-pie -mstrict-align \
          -mgeneral-regs-only -mcpu=cortex-a53 -MMD -MP

LOADER_OBJS := start.o loader.o sd.o
KERNEL_OBJS := entry.o kernel.o
OBJS := $(LOADER_OBJS) $(KERNEL_OBJS)
QEMU := qemu-system-aarch64 -M raspi3b -kernel bootloader.img \
        -serial stdio -display none -monitor none

.DELETE_ON_ERROR:
.PHONY: all loader kernel card run-loader run trace check inspect clean help
all: loader card
loader: bootloader.img
kernel: kernel.img
card: sd.img

# Step 2. The loader and kernel each have their own _start.
start.o: start.S Makefile
	$(CC) $(CFLAGS) -c $< -o $@

# kernel.S and kernel.c must produce different objects.
entry.o: kernel.S Makefile
	$(CC) $(CFLAGS) -c $< -o $@

loader.o sd.o kernel.o: %.o: %.c Makefile
	$(CC) $(CFLAGS) -c $< -o $@

bootloader.elf: $(LOADER_OBJS) loader.ld
	$(LD) -T loader.ld -o $@ $(LOADER_OBJS)

kernel.elf: $(KERNEL_OBJS) kernel.ld
	$(LD) -T kernel.ld -o $@ $(KERNEL_OBJS)

bootloader.img kernel.img: %.img: %.elf
	$(OBJCOPY) -O binary $< $@

# Step 3. Both targets work before you have a card builder.
debug-loader: QEMU_EXTRA = $(QEMU_DEBUG)
run-loader debug-loader: loader
	$(QEMU) $(QEMU_EXTRA)

check: loader kernel
	$(CROSS)nm -n bootloader.elf | grep -E '^0*80000 [Tt] _start$$'
	$(CROSS)nm -n kernel.elf | grep -E '^0*100000 [Tt] _start$$'
	wc -c kernel.img
	@test "$$(wc -c < kernel.img)" -le 512 || { echo "Kernel exceeds one sector"; exit 1; }
	od -An -tx1 -N 8 kernel.img
	@test "$$(od -An -tx1 -N 8 kernel.img | tr -d '[:space:]')" = 020000144b524e31 || \
	    { echo "Check the first branch and KRN1 marker in kernel.S"; exit 1; }
	@grep -aFq 'Hello from kernel' kernel.img || { echo "Missing greeting in kernel.img"; exit 1; }
	@if grep -aFq 'Hello from kernel' bootloader.img; then echo "Move the greeting out of the loader"; exit 1; fi
	@echo "PASS: both entry points, kernel size, first instruction, marker and greeting"

# Step 4. Your script reads kernel.img and writes the raw SD image.
sd.img: kernel.img mkcard.py
	python3 mkcard.py
	@test -f $@ && test "$$(wc -c < $@)" -eq 67108864 || \
	    { echo "mkcard.py must create a 64 MiB sd.img"; exit 1; }

# LBA only selects the sector to display. The loader must consult the MBR.
LBA ?= 2048
inspect: card
	od -An -tx1 -j 446 -N 64 sd.img
	od -An -tx1 -j 510 -N 2 sd.img
	od -An -tx1 -j $$(( $(LBA) * 512 )) -N 8 sd.img

# Step 8. QEMU launches only the loader. The kernel lives on the card.
trace: QEMU_EXTRA := -trace enable=sdhci_send_command
debug: QEMU_EXTRA = $(QEMU_DEBUG)
run trace debug: all
	$(QEMU) -drive file=sd.img,if=sd,format=raw,snapshot=on $(QEMU_EXTRA)

# The kernel arrives via SD. Give GDB its symbols without copying code into RAM.
.PHONY: debug debug-loader gdb-loader
DEBUG_ELF := bootloader.elf
GDB_SYMBOLS := -ex 'with confirm off -- add-symbol-file kernel.elf 0x100000'
gdb-loader: GDB_SYMBOLS :=
gdb-loader: gdb
include ../debug.mk

clean:
	rm -f $(OBJS) $(OBJS:.o=.d) bootloader.elf kernel.elf bootloader.img kernel.img sd.img

help:
	@printf '%s\n' \
	    'Run these commands inside sd-lab. Write the sources as you go.' \
	    'make loader      Build start.S, loader.c, sd.c and loader.ld' \
	    'make run-loader  Start just the loader in QEMU' \
	    'make kernel      Build kernel.S, kernel.c and kernel.ld' \
	    'make check       Check both entries and inspect the kernel' \
	    'make card        Run your mkcard.py when the card needs rebuilding' \
	    'make inspect     Show the MBR entries, signature and kernel bytes' \
	    'make             Build the loader, kernel and SD card' \
	    'make run         Boot with the SD card attached' \
	    'make trace       Boot and trace SD commands' \
	    'make debug       Pause QEMU at startup with the SD card attached' \
	    'make gdb         Attach GDB in a second terminal and stop at 0x80000' \
	    'make debug-loader / make gdb-loader    Debug before the SD card is ready' \
	    'make clean       Remove generated files, including sd.img'

# Give a useful first error even in a fresh checkout.
SOURCES := start.S loader.c sd.c loader.ld kernel.S kernel.c kernel.ld mkcard.py
MISSING := $(filter-out $(wildcard $(SOURCES)),$(SOURCES))
ifneq ($(strip $(MISSING)),)
$(MISSING):
	@echo "Create sd-lab/$@ first. See steps 2-4 in docs/Osher-ARM64-SD-Boot.md." >&2
	@exit 1
endif

-include $(OBJS:.o=.d)
