run : kernel8.img
	qemu-system-aarch64 -M raspi3b -kernel kernel8.img -serial stdio -display none
kernel8.elf : boot.S kernel.c linker.ld
	aarch64-linux-gnu-gcc -Wall -O2 -g -ffreestanding -nostdlib -nostartfiles -mgeneral-regs-only -fno-pic -no-pie -T linker.ld boot.S kernel.c -Wl,--build-id=none -o kernel8.elf
kernel8.img: kernel8.elf
	aarch64-linux-gnu-objcopy -O binary kernel8.elf kernel8.img
