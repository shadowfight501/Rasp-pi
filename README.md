# Bare-metal ARM64 on Raspberry Pi 3

Osher, your goal is to watch your own bootloader read a kernel from an SD card, jump into it and print `Hello from kernel` in QEMU.

## Start here

1. **[Makefile and GDB with QEMU](docs/Osher-Makefile-and-GDB.md)** · [PDF](docs/Osher-Makefile-and-GDB.pdf)
   Start in the **repository root** with the first three sections. Run your existing kernel, step from `boot.S` into `kernel_main` and use GDB to investigate the missing hex digit in `uart_puthex`. Keep the rest of the guide handy as a command reference.

2. **[Load a kernel from an SD card](docs/Osher-ARM64-SD-Boot.md)** · [PDF](docs/Osher-ARM64-SD-Boot.pdf)
   Follow steps 1–9 in order. Move into **`sd-lab/`** when step 1 asks you to. The Makefile is ready for you to write the loader, kernel and card builder. Finish by stepping through `br x0` in GDB and watching the CPU execute the first kernel instruction at `0x100000`.

**After guide 1** · [Inside ARM64 `kprintf`](docs/Osher-kprintf-ARM64.md) · [PDF](docs/Osher-kprintf-ARM64.pdf)

Follow 42 from register `x1` to `va_arg` in GDB. See how `va_start` sets up the next read, then write your own kernel headers.

**Before the SD lab** · [Separate compilation and linking](docs/Osher-Compilation-and-Linking.md) · [PDF](docs/Osher-Compilation-and-Linking.pdf)

Stay in the repository root. Build `kernel.c`, `kprintf.c` and `uart.c` separately, see how the linker fills in a call to `kprintf` and catch the first letter of `plain text` in GDB.

**Check your directory before running `make run`.** In the root it starts your original kernel. In `sd-lab/` it starts your loader with the SD image attached.

## Progress checklist

To record your progress, edit this README, change `[ ]` to `[x]` on each completed line and commit the change. Start with the first empty box.

### 1. Run and debug the original kernel · Makefile and GDB, sections 1–3

- [x] Boot at `0x80000`, set up the stack on core 0 and call `kernel_main` from `boot.S`.
- [x] Print `plain text` and the formatting tests through PL011 in QEMU.
- [ ] Run `make debug` and `make gdb` in two terminals. Stop in `kernel_main` and inspect `sp`.
- [ ] Step into `kprintf`, inspect `fmt[i]` and use `bt` to find the caller.
- [ ] Find the missing hex digit in `uart_puthex`. Fix it and verify that 255 prints as `0x00000000000000FF`.
- [ ] [Trace `kprintf` in GDB](docs/Osher-kprintf-ARM64.md#watch-one-load-in-gdb). Follow 42 from `x1` to its stack slot. Check that `va_start` sets `args.__gr_offs` to `-56` and the first `va_arg` advances it to `-48`.
- [ ] [Write your own kernel headers](docs/Osher-kprintf-ARM64.md#write-your-own-kernel-headers). Add include guards to `kprintf.h` and `uart.h`. Verify that each header passes `-fsyntax-only` on its own.
- [ ] [Compile and link the three C files](docs/Osher-Compilation-and-Linking.md). Build `kernel.o`, `kprintf.o` and `uart.o` separately, then link them with `boot.o`. Check that `make run` prints the same text and `bt 3` in GDB shows all three C files.

### 2. Build two images · SD guide, steps 1–3

- [ ] In `sd-lab/`, run `make run-loader` and see `loader: start` before attaching a card.
- [ ] Run `make check`. Verify the loader starts at `0x80000`, the kernel starts at `0x100000` and the kernel fits in 512 bytes.

### 3. Prepare the card and controller · SD guide, steps 4–6

- [ ] Create `sd.img` with `make card`. Use `make inspect` to find the MBR signature `55 AA` and the marker `4b 52 4e 31` (`KRN1`) at offset 4 in sector 2048.
- [ ] Reset the SD controller, enable its clock and send CMD0. Make each wait time out on failure.
- [ ] Initialize the 64 MiB card and see `loader: SD byte mode`.

### 4. Load the kernel and prove where it came from · SD guide, steps 7–8

- [ ] Read sector 0, validate the MBR and get the kernel’s starting LBA from the partition table.
- [ ] Read the kernel sector into RAM at `0x100000`, check `KRN1` and jump. See `Hello from kernel`.
- [ ] Run `make trace` and identify both CMD17 reads.
- [ ] Move the kernel to LBA 4096 and put its partition entry in MBR slot 3. Boot it again with the same loader.
- [ ] Zero the kernel sector in a test image. Confirm the loader stops before the jump.
- [ ] Restore the kernel with a different greeting. See the new text without changing the loader.

### 5. Watch the handoff · SD guide, step 9

- [ ] In GDB, stop at `enter_kernel`. Check `x0` and the eight bytes at `0x100000`.
- [ ] Step through `br x0` with `si`. Watch the PC reach `0x100000`, then `0x100008`. Use `thbreak kernel_main` and `continue` to stop in C.
