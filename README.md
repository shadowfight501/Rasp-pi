# Bare-metal ARM64 on Raspberry Pi 3

Osher, your goal is to watch your own bootloader read a kernel from an SD card, jump into it and print `Hello from kernel` in QEMU.

## Start here

1. **[Makefile and GDB with QEMU](docs/Osher-Makefile-and-GDB.md)** · [PDF](docs/Osher-Makefile-and-GDB.pdf)
   Start in the **repository root** with the first three sections. Run your existing kernel, step from `boot.S` into `kernel_main` and use GDB to investigate the missing hex digit in `uart_puthex`. Keep the rest of the guide handy as a command reference.

2. **[Load a kernel from an SD card](docs/Osher-ARM64-SD-Boot.md)** · [PDF](docs/Osher-ARM64-SD-Boot.pdf)
   Follow steps 1–9 in order. Move into **`sd-lab/`** when step 1 asks you to. The Makefile is ready for you to write the loader, kernel and card builder. Finish by stepping through `br x0` in GDB and watching the CPU execute the first kernel instruction at `0x100000`.

**Check your directory before running `make run`.** In the root it starts your original kernel. In `sd-lab/` it starts your loader with the SD image attached.
