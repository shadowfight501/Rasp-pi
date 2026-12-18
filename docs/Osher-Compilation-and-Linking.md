# Separate compilation and linking

For Osher · [Rasp-pi](https://github.com/shadowfight501/Rasp-pi) · QEMU raspi3b · AArch64

Osher, how can GCC compile a call to `kprintf` without seeing its body? Follow the first letter **p** in your test from `kernel_main` to the UART. You will build each file on its own, see the linker fill in a branch instruction and stop on that letter in GDB.

```c
kprintf("plain text\n");
```

### 01 · See what your Makefile builds today

Work in the **repository root** with the tools from the Makefile and GDB guide. Run `make run` once, save the UART output for comparison and stop QEMU with **Ctrl+C**. Then try these Bash commands before you edit anything.

```bash
make -Bn kernel8.elf
aarch64-linux-gnu-gcc -ffreestanding -E -P kernel.c | grep '^void '
```

At revision `ca20720`, the GCC command lists just `boot.S` and `kernel.c` as source files. The second command stops after preprocessing. Find the `void kprintf` line without a semicolon. Its body came from `#include "kprintf.c"`.

A C file after preprocessing, including the text pulled in by `#include`, forms one **translation unit**. Listing `kprintf.c` as a Make prerequisite tells Make when to rebuild. Only the recipe tells GCC which files to compile.

### 02 · Draw the build you want

```text
boot.S     --> boot.o     --+
kernel.c   --> kernel.o   --+     linker.ld
kprintf.c  --> kprintf.o  --+        |
uart.c     --> uart.o     --+----> link ----> kernel8.elf
                                                 |
                                              objcopy
                                                 |
                                            kernel8.img
```

Each arrow on the left creates one relocatable object file. The linker combines the four objects into an ELF executable. GDB reads that ELF. QEMU boots the raw image produced by `objcopy`.

### 03 · Choose your starting point

If you already did the header exercise in the `kprintf` guide, keep your headers and skip edits you have made. That exercise kept UART in `kernel.c`. Here you will move it into `uart.c`. Stay out of `sd-lab/` for this exercise.

[Root Makefile](https://github.com/shadowfight501/Rasp-pi/blob/ca207206a231657b95d71f2d84009b637eab3bf2/Makefile#L6-L10) · [GCC · includes](https://gcc.gnu.org/onlinedocs/cpp/Include-Operation.html) · [Tool setup](https://github.com/shadowfight501/Rasp-pi/blob/main/docs/Osher-Makefile-and-GDB.md) · [Header exercise](https://github.com/shadowfight501/Rasp-pi/blob/main/docs/Osher-kprintf-ARM64.md#write-your-own-kernel-headers)

## Separate declarations and definitions

A **declaration** tells the compiler the name and type of a function. A **definition** supplies its body. Share declarations through headers. Define each public function once.

### 01 · Check the two headers

```c
// kprintf.h
#ifndef KERNEL_KPRINTF_H
#define KERNEL_KPRINTF_H

void kprintf(const char *fmt, ...);

#endif
```

```c
// uart.h
#ifndef KERNEL_UART_H
#define KERNEL_UART_H
#include <stdint.h>
void uart_putc(char c);
void uart_puts(const char *s);
void uart_puthex(uint64_t n);
void uart_decimal(uint64_t n);
#endif
```

The guards prevent repeated inclusion in one translation unit. `uart.h` gets `uint64_t` from `<stdint.h>`, even when you include `uart.h` first.

### 02 · Separate the caller from the formatter

**kernel.c** · Keep `kernel_main` and its tests. Its only include should now be `#include "kprintf.h"`. Move the UART code as described below. Remove `#include "kprintf.c"`.

**kprintf.c** · Keep your function body. Start the file with these three includes. The prototype lets GCC check the definition. The next two headers supply `va_list` and the UART declarations.

```c
#include "kprintf.h"
#include <stdarg.h>
#include "uart.h"
```

### 03 · Move the working UART code once

**uart.c** · The original file already contains a second copy of all four UART functions. Replace its contents with the lines below followed by the four working bodies from `kernel.c`. Preserve any fix you made to `uart_puthex`.

```c
#include "uart.h"

static volatile uint32_t * const reg = (volatile uint32_t *)0x3F201000;
static volatile uint32_t * const FR  = (volatile uint32_t *)0x3F201018;
```

Remove both pointers and all four UART definitions from `kernel.c`. Here `static` keeps the pointer names private to `uart.c`, `const` fixes each pointer and `volatile` tells GCC that accessing the device register matters. Keep the UART functions public.

[Original kernel.c](https://github.com/shadowfight501/Rasp-pi/blob/ca207206a231657b95d71f2d84009b637eab3bf2/kernel.c#L1-L72) · [kprintf.c](https://github.com/shadowfight501/Rasp-pi/blob/ca207206a231657b95d71f2d84009b637eab3bf2/kprintf.c) · [uart.c](https://github.com/shadowfight501/Rasp-pi/blob/ca207206a231657b95d71f2d84009b637eab3bf2/uart.c) · [Header guards](https://gcc.gnu.org/onlinedocs/cpp/Once-Only-Headers.html)

## Compile one object at a time

Run the manual steps in one **Bash** terminal. The array keeps the flags consistent. Wait until you update the Makefile before using `make` again.

### 01 · Stop before linking

```bash
cross=aarch64-linux-gnu-
cc=${cross}gcc
flags=(-Wall -O0 -g -ffreestanding -mgeneral-regs-only
       -fno-pic -fno-pie -fno-stack-protector)

"$cc" "${flags[@]}" -c boot.S    -o boot.o
"$cc" "${flags[@]}" -c kernel.c  -o kernel.o
"$cc" "${flags[@]}" -c kprintf.c -o kprintf.o
"$cc" "${flags[@]}" -c uart.c    -o uart.o
```

`-c` stops after creating the object. For C, GCC preprocesses, compiles and assembles. The capital `.S` requests preprocessing before assembly. `-O0 -g` keeps debugging simple.

`kernel.o` can exist before `kprintf.o`. The prototype tells GCC how to pass the arguments. The destination address can wait until link time.

### 02 · Read the symbol table

```bash
"${cross}nm" -g boot.o kernel.o kprintf.o uart.o
```

`nm -g` lists external symbols. A `T` here marks a function defined in a code section. A `U` marks a name this object needs another object to supply.

| Object | T · defines | U · needs |
| --- | --- | --- |
| `boot.o` | _start | kernel_main |
| `kernel.o` | kernel_main | kprintf |
| `kprintf.o` | kprintf | uart_putc, uart_puts, uart_puthex, uart_decimal |
| `uart.o` | All four UART functions | None in this build |

### 03 · Predict what the linker must do

Match `U kprintf` in `kernel.o` to `T kprintf` in `kprintf.o`. Do the same for `uart_putc`. Several functions can start at offset zero because their code is still in separate sections.

Errors about `va_list`, `uint64_t` or `FR`? Check the includes and pointers first.

[GCC · build stages](https://gcc.gnu.org/onlinedocs/gcc/Overall-Options.html) · [GNU nm](https://sourceware.org/binutils/docs/binutils/nm.html) · [Boot code](https://github.com/shadowfight501/Rasp-pi/blob/ca207206a231657b95d71f2d84009b637eab3bf2/boot.S)

## Link the objects into one kernel

Once all four objects exist, the linker can match symbol names, place sections in memory and fix instructions that depend on the final addresses. Start with one deliberately incomplete link.

### 01 · Leave out uart.o and read the error

```bash
"$cc" -nostdlib -no-pie -T linker.ld -Wl,--build-id=none \
    -o missing-uart.elf boot.o kernel.o kprintf.o
```

Expect the command to fail. Look for `undefined reference to uart_putc` and the other UART names. The declarations in `uart.h` let GCC compile `kprintf.c`. Only `uart.o` supplies the missing machine code. If this succeeds, check for stray UART bodies in `kernel.c`.

### 02 · Link all four objects and request a map

```bash
"$cc" -nostdlib -no-pie -T linker.ld -Wl,--build-id=none \
    -Wl,-Map=kernel8.map -o kernel8.elf boot.o kernel.o kprintf.o uart.o
"${cross}nm" -u kernel8.elf
"${cross}nm" -ng kernel8.elf
```

GCC now runs the linker. `-nostdlib` skips standard startup files and libraries. `boot.o` supplies `_start`. Use `-T` to select your script. `-Wl,` passes options to the linker, including the request for a map of each object’s sections.

**Check** `nm -u`. It should print nothing. The next command sorts global symbols by address. Find `_start` at `0x80000` and the functions you saw in the separate objects.

### 03 · Read your linker script alongside the map

```text
. = 0x80000;
.text : {KEEP(*(.text.boot))*(.text*)}
.rodata : { *(.rodata*) }
.data   : { *(.data*) }
.bss    : { *(.bss*) }
```

The dot is the current output address. The script places `.text.boot` first, so the image starts with your assembly. `KEEP` protects that section if section garbage collection is enabled. The remaining code follows in `.text`. Look for format strings in `.rodata`.

Writable initialized data goes in `.data`. Zero-initialized storage normally goes in `.bss`. Those sections may be empty here. If you rely on `.bss` later, your startup code must ensure it is zero before calling C.

```bash
grep -E '^[ ]+\.text(\.boot)?[ ]' kernel8.map
```

[Your linker.ld](https://github.com/shadowfight501/Rasp-pi/blob/ca207206a231657b95d71f2d84009b637eab3bf2/linker.ld) · [GNU ld · scripts](https://sourceware.org/binutils/docs/ld/Scripts.html) · [GCC · link options](https://gcc.gnu.org/onlinedocs/gcc/Link-Options.html)

## Watch the linker patch a call

Find the first `bl` in `kernel_main`. In this example it calls `kprintf` to print `plain text`. These listings use `aarch64-elf-gcc` 16.2 at `-O0`. Your offsets may differ. Use the same call in your own two listings.

### 01 · Before linking, look for a relocation

```bash
"${cross}objdump" -dr kernel.o
```

```text
10:  94000000    bl    0 <kprintf>
10:  R_AARCH64_CALL26   kprintf
```

The first `10` is hexadecimal offset `0x10` in this object’s code section. The instruction has a placeholder displacement. The second line is a **relocation**, a record asking the linker to fill in this particular call once it knows where `kprintf` lives.

### 02 · After linking, compare the instruction words

```bash
"${cross}objdump" -d --disassemble=kernel_main kernel8.elf
```

```text
80030:  94000011    bl    80074 <kprintf>
80050:  94000009    bl    80074 <kprintf>
```

Here `kernel_main` starts at `0x80020`, so the first call is at `0x80020 + 0x10 = 0x80030`. The destination is `0x80074`. For this direct ARM64 branch, `bl` encodes the signed distance from the address of the branch itself in units of four bytes. The low 26 bits hold this displacement.

```text
0x80074 - 0x80030 = 0x44 bytes
0x44 / 4          = 0x11 instructions
0x94000000 | 0x11 = 0x94000011
```

**Try the second call.** It has the same destination but starts closer to it. The distance is `0x24` bytes, or nine instructions. Find the final `09` in the second instruction word.

### 03 · Find a call from kprintf to uart_putc

```bash
"${cross}objdump" -dr kprintf.o | grep CALL26
"${cross}objdump" -d --disassemble=kprintf kernel8.elf | grep uart_putc
```

Find a relocation for `uart_putc` in the first listing. In the second, check the destination against the address of `uart_putc` from `nm`. The same process connected your formatter to your driver.

[Arm · AArch64 ELF relocations](https://github.com/ARM-software/abi-aa/blob/main/aaelf64/aaelf64.rst) · [GNU objdump](https://sourceware.org/binutils/docs/binutils/objdump.html)

## Track dependencies in Make

In the **root Makefile**, replace the old `kernel8.elf` and `kernel8.img` rules and their comment. Keep `run`, `debug`, the SD targets and `include debug.mk`. Use a **Tab** for each recipe.

```makefile
SHELL := /bin/bash
CROSS ?= aarch64-linux-gnu-
CC := $(CROSS)gcc
OBJS := boot.o kernel.o kprintf.o uart.o
CFLAGS := -Wall -O0 -g -ffreestanding -mgeneral-regs-only \
          -fno-pic -fno-pie -fno-stack-protector -MMD -MP
LDFLAGS := -nostdlib -no-pie -T linker.ld -Wl,--build-id=none \
           -Wl,-Map=kernel8.map

boot.o: boot.S Makefile
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.c Makefile
	$(CC) $(CFLAGS) -c $< -o $@

kernel8.elf: $(OBJS) linker.ld Makefile
	$(CC) $(LDFLAGS) -o $@ $(OBJS)

kernel8.img: kernel8.elf
	$(CROSS)objcopy -O binary $< $@

-include $(OBJS:.o=.d)
```

### 01 · Read one rule with the names filled in

In the `%.o` rule for `kprintf.o`, `$<` expands to the first prerequisite, `kprintf.c`. The target `$@` is `kprintf.o`. Link only `$(OBJS)`. The script goes through `-T linker.ld`.

GCC writes header dependencies to `.d` files with `-MMD`. The `-MP` option adds empty rules for headers. The last line reads the files once they exist. A Makefile edit also rebuilds the objects.

### 02 · Test the dependency graph without editing a file

```bash
make -B kernel8.img
cat kprintf.d
make -n -W uart.c kernel8.img
make -n -W uart.h kernel8.img
```

`-n` prints commands. `-W` simulates an edit. Changing `uart.c` rebuilds only `uart.o` before linking. Changing `uart.h` also rebuilds `kprintf.o`. Which edit would trigger only linking and image conversion?

[GCC · dependencies](https://gcc.gnu.org/onlinedocs/gcc/Preprocessor-Options.html) · [Make · dry runs](https://man7.org/linux/man-pages/man1/make.1.html)

## Catch the first letter in GDB

`objcopy -O binary` writes loadable bytes to `kernel8.img`. GDB reads symbols and source lines from `kernel8.elf`. Keep the two from the same build.

```bash
make -n -W linker.ld kernel8.img
make run
```

Changing `linker.ld` triggers linking and image conversion. Boot with `make run`, compare the output with the original and stop QEMU with **Ctrl+C**.

### 01 · Stop where the three C files meet

Run `make debug` in terminal 1, then `make gdb` in terminal 2. With `plain text` as the first test, enter these commands at the GDB prompt after stopping at `_start`.

```gdb
thbreak *kprintf
continue
x/s $x0
thbreak uart_putc
continue
p/c c
bt 3
```

Check `x0` for the format string, then look for `112` and **p** in `uart_putc`. Read the backtrace from the bottom up.

```text
#0  uart_putc     at uart.c
#1  kprintf       at kprintf.c
#2  kernel_main   at kernel.c
```

Use `detach`, then `quit`. Stop QEMU in terminal 1 with **Ctrl+C**.

### 02 · If something breaks, identify the stage

| Symptom | Where to look |
| --- | --- |
| `unknown type name` | Compile step. Check the includes in the failing file. |
| `undefined reference` | Link step. Match each U to a T with nm -g. |
| `multiple definition` | Look for an included .c file or two copies of the same body. |
| `missing separator` | Makefile. Verify that the recipe starts with a Tab. |

**Done when** the output matches, the ELF has no unresolved symbols and GDB shows all three files. Commit only your sources, headers and Makefile.

[GNU objcopy](https://sourceware.org/binutils/docs/binutils/objcopy.html) · [GDB · stack frames](https://sourceware.org/gdb/current/onlinedocs/gdb.html/Frames.html)
