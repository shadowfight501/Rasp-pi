# Hello from kernel

For Osher · [Rasp-pi, bc301ac](https://github.com/shadowfight501/Rasp-pi/tree/bc301ac246764a334aae74164b82ac34c03de713) · QEMU raspi3b · AArch64

Osher, your `boot.S` already gets the CPU into C. Use that code to print one line in the same terminal where you start QEMU. You only need to edit **one function** in `kernel.c`.

### 01 · Run your current kernel first

Open a Bash terminal in the `Rasp-pi` folder, next to `Makefile`. Build and run the project as it stands. The `-B` flag forces a fresh build.

```bash
make -B run
```

Look for `plain text` followed by your formatting tests. That first line proves the CPU reached C and sent bytes through the UART. Press **Ctrl+C** to stop QEMU before editing.

### 02 · Replace only kernel_main

In `kernel.c`, find `void kernel_main()` near the bottom. Replace that function, including its closing brace, with this one. Keep everything above it.

```c
void kernel_main(void)
{
    uart_puts("Hello from kernel\r\n");
    while (1) {}
}
```

Your `uart_puts` sends each character directly. The final `\r\n` moves the cursor to the start of the next line. The loop keeps the CPU in your kernel after it prints.

### 03 · Save, rebuild and check the terminal

```bash
make -B run
```

After the build commands, your kernel should print exactly one line.

```text
Hello from kernel
```

**The quiet terminal means you’re done.** The loop is still running. Press **Ctrl+C** to exit. To prove you control the output, change one word, save and run the same command again.

### If a tool is missing on Debian or Ubuntu

```bash
sudo apt update
sudo apt install make gcc-aarch64-linux-gnu \
    binutils-aarch64-linux-gnu qemu-system-arm
```

## How did the first H get there?

Follow one character from the first instruction in your image to the terminal. You can check each step against the code you already wrote.

### 01 · Find the first instruction

After stopping QEMU, inspect the ELF file. It still has names such as `_start`. The raw `kernel8.img` that QEMU loads contains the bytes to run.

```bash
aarch64-linux-gnu-objdump -d kernel8.elf | head -n 19
```

In `linker.ld`, you chose `0x80000` and put `.text.boot` first. Look for these instructions in the output. The address of `kernel_main` can change between builds.

```text
0000000000080000 <_start>:
   80000:  d53800a0    mrs   x0, mpidr_el1
   ...
   80018:  9100003f    mov   sp, x1
   8001c:  94000114    bl    8046c <kernel_main>
```

### 02 · Trace the jump into C

**Which core prints?** In `boot.S`, `and x2,x0,#3` extracts the core number on this Pi. Core 0 takes the `cbz` branch to `label`. Any other core entering here waits in `sleep`.

**Where is the stack?** You set `sp` to `0x80000`. The stack grows down into lower addresses. Your code starts at that address and extends upward. Then `bl kernel_main` calls C.

### 03 · Follow the byte to your terminal

The first character is `H` (hex `0x48`). In `kernel.c`, `uart_puts` passes it to `uart_putc`. That function waits while bit 5 at `0x3F201018` says the transmit queue is full. It then writes the byte to the PL011 data register at `0x3F201000`.

**Keep your Makefile’s `-serial stdio`.** It connects the first serial port, PL011, to your terminal. The plan’s `-serial null -serial stdio` would discard your output and listen to the mini UART instead. HDMI stays blank in this exercise.

### If you still see the old text

Check that you saved `kernel.c`. Your Makefile compiles `boot.S` and `kernel.c` only. The UART routines in `uart.c` are a second copy, so editing them has no effect on this build. Run `make -B run` from the folder you edited.

**Test scope**  ·  Verified with AArch64 ELF GCC 16.2 and QEMU 11.1.4. The commands here use your Linux tool names. A physical Pi also needs pin routing and UART setup.

[boot.S](https://github.com/shadowfight501/Rasp-pi/blob/bc301ac246764a334aae74164b82ac34c03de713/boot.S) · [kernel.c](https://github.com/shadowfight501/Rasp-pi/blob/bc301ac246764a334aae74164b82ac34c03de713/kernel.c) · [Makefile](https://github.com/shadowfight501/Rasp-pi/blob/bc301ac246764a334aae74164b82ac34c03de713/Makefile) · [QEMU serial ports](https://github.com/qemu/qemu/blob/master/hw/arm/bcm2835_peripherals.c) · [BCM2835 manual, §13](https://datasheets.raspberrypi.com/bcm2835/bcm2835-peripherals.pdf)

## Where did the last digit go?

Osher, your original `kprintf` test passes `255` to `%x`. That’s `FF` in hex. Look at the end of the number your kernel printed in QEMU. Only one `F` made it to the terminal.

```text
Observed    0x00000000000000F
Expected    0x00000000000000FF
```

### 01 · Make the bug easy to see

Try two numbers that differ only in the last digit. In `kernel_main`, keep the greeting and insert these four lines just before `while (1) {}`. Call `uart_puthex` directly so you can test it on its own.

```c
uart_puthex(0xA0);
uart_puts("\r\n");
uart_puthex(0xAF);
uart_puts("\r\n");
```

Run `make -B run`. Both numbers print as `0x00000000000000A`. Press **Ctrl+C**.

### 02 · Trace the last two iterations

Find `uart_puthex` in **kernel.c**. This build uses that copy. Each hex digit represents four bits, so a 64-bit value needs 16 digits when you include leading zeros.

```c
int shift = 60,digit;
while(shift > 0)
{
    digit = (n >> shift & 15);
    shift -= 4;
    /* ... */
}
```

**Hint**  ·  Write down the shifts the loop actually uses, starting with `60, 56, 52`. For `0xAF`, a shift of 4 selects the `A`. Which shift selects the `F`? Does the loop run for that value?

### 03 · Check your fix

Change the loop condition and run `make -B run` again. Look for these two lines below the greeting. Count the digits after `0x` and check the last one on each line.

```text
0x00000000000000A0
0x00000000000000AF
```

Test `255` again. When you see both Fs, remove the four test lines and keep the greeting.
