# `va_start` and `va_arg` in ARM64 `kprintf`

For Osher · [Rasp-pi](https://github.com/shadowfight501/Rasp-pi) · QEMU raspi3b · AArch64

Osher, follow the number **42** from your call in `kernel_main` to the instruction that reads it inside `kprintf`. Along the way, you can see why this works before you have a C runtime.

```c
kprintf("%d %x %s %c\n", 42, 255, "str", '!');
```

### 01 · Who knows which argument comes next?

In `void kprintf(const char *fmt, ...)`, `fmt` is the last named parameter. The dots stand for the extra arguments. Your loop reads the format string. When it sees `%d`, it asks for an `int`.

```c
va_list args;                 // track the next argument
va_start(args, fmt);          // initialize args for the first extra value
// Inside case 'd' in your loop
uart_decimal(va_arg(args, int));
// After the loop
va_end(args);                 // finish this traversal
```

In this GCC build, `<stdarg.h>` expands the macros to `__builtin_c23_va_start` and `__builtin_va_arg`. GCC emits instructions directly, even at `-O0`. Your loop alone reads `fmt`. The macros have no count or list of types.

### 02 · Read the call in kernel_main

```asm
8052c  mov   w4, #0x21          // '!' as an int
80530  adrp  x0, 0x80000        // address of a 4 KiB page
80534  add   x3, x0, #0x588     // x3 points to "str"
80538  mov   w2, #0xff          // 255
8053c  mov   w1, #0x2a          // 42
80540  adrp  x0, 0x80000
80544  add   x0, x0, #0x590     // x0 points to the format string
80548  bl    0x80020            // save the return address and call kprintf
```

Read the registers at `bl`. The format pointer occupies `x0`, so the first extra argument arrives in `x1`. Each `wN` names the low 32 bits of `xN`. Writing `w1` clears the upper 32 bits of `x1`.

### 03 · Compare your build

```bash
make -B kernel8.elf
aarch64-linux-gnu-objdump -d --no-show-raw-insn kernel8.elf
```

From the **repository root**, compare your output with this `aarch64-elf` GCC 16.2 build of `c0cb642` at `-O0 -g -mgeneral-regs-only`. Addresses and registers may vary. Match the C lines first.

[kernel.c · call](https://github.com/shadowfight501/Rasp-pi/blob/c0cb642c9af1914a6550772e62d23858b0376763/kernel.c#L63-L68) · [kprintf.c · loop](https://github.com/shadowfight501/Rasp-pi/blob/c0cb642c9af1914a6550772e62d23858b0376763/kprintf.c#L2-L42) · [GCC stdarg.h](https://github.com/gcc-mirror/gcc/blob/master/gcc/ginclude/stdarg.h) · [Makefile](https://github.com/shadowfight501/Rasp-pi/blob/c0cb642c9af1914a6550772e62d23858b0376763/Makefile#L6-L10)

## How `va_start` sets up the next read

On ARM64 this call can use `x0` through `x7` for arguments. The UART functions can reuse these registers, so GCC saves them on entry to `kprintf`.

### 01 · Make room for the saved registers

```asm
80020  stp  x29, x30, [sp, #-144]!  // move sp down, save frame and return
80024  mov  x29, sp                 // use the new sp as the frame pointer
80028  str  x0, [sp, #24]           // fmt has its own slot
8002c  str  x1, [sp, #88]           // 42
80030  str  x2, [sp, #96]           // 255
80034  str  x3, [sp, #104]          // pointer to "str"
80038  str  x4, [sp, #112]          // 33
8003c  str  x5, [sp, #120]
80040  str  x6, [sp, #128]
80044  str  x7, [sp, #136]
```

The `!` updates the stack pointer `sp` from `0x7fff0` to `0x7ff60`. Use this new value below. GCC saves seven possible slots even though you passed only four extra arguments. Ignore the last three.

### 02 · Decode va_start(args, fmt)

In this build, `args` is a `va_list` structure at `sp + 40`. Line 5 of `kprintf.c` initializes its five fields. Each `str` stores one field. Look for the value -56 below.

```asm
80048  add  x0, sp, #0x90       // 144 bytes back up to the entry sp
8004c  str  x0, [sp, #40]       // args.__stack   = first stack address
80050  add  x0, sp, #0x90
80054  str  x0, [sp, #48]       // args.__gr_top  = end of saved x slots
80058  add  x0, sp, #0x50
8005c  str  x0, [sp, #56]       // args.__vr_top  (unused here)
80060  mov  w0, #-56            // 0xffffffc8 as a signed 32-bit value
80064  str  w0, [sp, #64]       // args.__gr_offs = -56 bytes
80068  str  wzr, [sp, #68]      // args.__vr_offs = 0
```

The floating-point and vector fields (`vr`) are unused with `-mgeneral-regs-only`. Here `__stack` and `__gr_top` happen to match. `__stack` points to incoming stack arguments. `__gr_top` points just past saved `x7`.

### 03 · Why does the offset start at -56?

Seven registers take 7 × 8 = 56 bytes. Count back from the end of the save area to find `x1`.

```text
__gr_top + __gr_offs  =  0x7fff0 - 56  =  0x7ffb8  =  sp + 88
```

[Arm AAPCS64 · variable arguments](https://github.com/ARM-software/abi-aa/blob/main/aapcs64/aapcs64.rst) · [GCC · AArch64 options](https://gcc.gnu.org/onlinedocs/gcc/AArch64-Options.html)

## How `va_arg` reads 42

When your loop sees `%d`, it asks for an `int`. See if you can spot the instruction that reads 42.

```c
uart_decimal(va_arg(args, int));
```

### 01 · Choose between saved registers and the caller’s stack

Here are the instructions that execute for 42. Gaps mark skipped code. In `[sp, #64]`, the byte offset 64 locates the field that holds the signed offset into the register save area.

```asm
80100  ldr   w1, [sp, #64]     // old __gr_offs = -56
80104  ldr   x0, [sp, #40]     // keep __stack ready as a fallback
80108  cmp   w1, #0
8010c  b.lt  0x80120           // negative, so try the saved registers
```

A negative offset means there are saved register slots left. Both areas live in memory now. What matters is how the caller originally passed the value.

### 02 · Advance the cursor and keep the old offset

```asm
80120  add   w2, w1, #8        // -56 + 8 = -48
80124  str   w2, [sp, #64]     // write the offset for the NEXT read
80128  ldr   w2, [sp, #64]
8012c  cmp   w2, #0
80130  b.le  0x80144           // this argument fits in the save area
```

An `int` here takes four bytes, but each saved `x` register occupies eight. The new offset is already in memory. **The old one is still in** `w1`. That is why the first read gets 42 instead of 255.

### 03 · Find the slot and load the integer

```asm
80144  ldr   x2, [sp, #48]     // __gr_top = 0x7fff0
80148  sxtw  x0, w1            // sign-extend the OLD offset, -56
8014c  add   x0, x2, x0        // x0 = 0x7ffb8, the address of saved x1
80150  ldr   w0, [x0]          // read four bytes, w0 = 42
80154  sxtw  x0, w0            // widen the signed int for the UART call
80158  bl    0x80440           // uart_decimal(42)
```

The first `sxtw` keeps the offset negative as it widens it to 64 bits. The `ldr` replaces the address in `x0` with 42. The second `sxtw` widens this value for the `uint64_t` parameter.

**Check the calls.** The only `bl` here calls your UART code. GCC finished `va_arg` inline.

[kprintf.c · %d](https://github.com/shadowfight501/Rasp-pi/blob/c0cb642c9af1914a6550772e62d23858b0376763/kprintf.c#L13-L15) · [uart_decimal](https://github.com/shadowfight501/Rasp-pi/blob/c0cb642c9af1914a6550772e62d23858b0376763/kernel.c#L38-L58) · [Arm · va_arg algorithm](https://github.com/ARM-software/abi-aa/blob/main/aapcs64/aapcs64.rst)

## Follow the rest of the format string

After `uart_decimal` returns, your loop prints a space and reaches `%x`. The space consumes no argument. Predict which saved register the new offset of -48 selects.

### 01 · Match each conversion to a saved register

| Format | Source | Offset before / after | Value read |
| --- | --- | --- | --- |
| `%d` | x1 at sp + 88 | -56 to -48 | 42 |
| `%x` | x2 at sp + 96 | -48 to -40 | 255 |
| `%s` | x3 at sp + 104 | -40 to -32 | Address of "str" |
| `%c` | x4 at sp + 112 | -32 to -24 | 33, the code for ! |

Both 42 and 255 are `int` literals. Your `%x` case reads an `int`. If a hex digit is missing, check whether `x0` already holds `0xff` when `uart_puthex` starts.

### 02 · Why do the loads have different widths?

```asm
801b0  ldr  w0, [x0]          // %x reads a 32-bit int
80210  ldr  x0, [x0]          // %s reads a 64-bit pointer
8026c  ldr  w0, [x0]          // %c reads an int
80270  and  w0, w0, #0xff     // keep one byte for uart_putc
```

These are separate cases. The type in `va_arg(args, T)` tells GCC what to load. In C, `'!'` has type `int`, and passing a `char` through `...` promotes it to `int` here too. Use `va_arg(args, int)` for `%c`.

For `%s`, your code requests `const char *`. To match that type exactly in C, try passing a variable declared as `const char *word = "str";`. Reading a missing argument or using an incompatible type can cause undefined behavior.

In `kprintf("100%%\n")`, the `%%` case prints a literal percent without calling `va_arg`. Finish every traversal with `va_end(args)`, even when GCC emits no instructions for it.

### 03 · What if you pass eight extra integers?

```c
kprintf("%d %d %d %d %d %d %d %d\n", 1, 2, 3, 4, 5, 6, 7, 8);
```

After the GDB exercise, replace the second call in a scratch copy and restart both terminals. Values 1 through 7 fill `x1` through `x7`. On the eighth read, `__gr_offs` is zero. The `b.lt` falls through, so GCC reads from `__stack` and advances it by eight bytes.

Try `thbreak kprintf.c:14 if args.__gr_offs == 0`, then `continue` and `x/wd args.__stack`. Expect 8 at the address where the caller put it.

[Your switch](https://github.com/shadowfight501/Rasp-pi/blob/c0cb642c9af1914a6550772e62d23858b0376763/kprintf.c#L9-L42) · [C · va_arg type rules](https://en.cppreference.com/c/variadic/va_arg) · [GCC · variable arguments](https://gcc.gnu.org/onlinedocs/gccint/Varargs.html)

## Watch one load in GDB

In the root, run `make -B debug` in one Bash terminal and `make gdb` in another. At `_start`, enter these GDB commands. Adjust the source lines if you edited the tests.

### 01 · Skip plain text and catch the second call

```gdb
thbreak kernel.c:66
continue
thbreak *kprintf
continue
info registers x0 x1 x2 x3 x4 sp
x/s $x0
x/s $x3
```

The star stops at entry. GDB may show an old `fmt` before the registers are saved. Trust `x/s $x0`. Look for 42 in `x1`, 255 in `x2`, the string at `x3` and 33 in `x4`.

### 02 · Predict the address before the CPU calculates it

```gdb
thbreak kprintf.c:14
continue
p args
set $slot = (char *)args.__gr_top + args.__gr_offs
x/4gx $slot
x/wd $slot
disassemble /s $pc,+96
```

Expect `__gr_offs = -56`. The cast counts bytes. Look for four eight-byte slots in hex, then 42 as a four-byte decimal integer. Press **Enter** to page through the disassembly.

### 03 · Step through the load

Find the load before the conversion and call to `uart_decimal`. Here it is `ldr w0, [x0]` at `0x80150`. **Use the address and registers from your build.**

```gdb
thbreak *0x80150
continue
x/i $pc
x/wd $x0
si
p/d $x0
p/d args.__gr_offs
```

Before `si`, the address should match `$slot`. After it, expect 42 and -48. Use `thbreak *uart_puthex`, `continue` and `p/x $x0` to see `0xff`. Type `detach` and `quit`, then **Ctrl+C** in terminal 1.

[Makefile and GDB guide](https://github.com/shadowfight501/Rasp-pi/blob/main/docs/Osher-Makefile-and-GDB.md) · [GDB · memory](https://sourceware.org/gdb/current/onlinedocs/gdb.html/Memory.html) · [GDB · disassembly](https://sourceware.org/gdb/current/onlinedocs/gdb.html/Machine-Code.html)

## Write your own kernel headers

Write a header for each kernel module. Put declarations in the header and each function body in one `.c` file. Do this after the GDB exercise because editing the build can move the code.

### 01 · Make the headers stand on their own

Keep the prototype in `kprintf.h`. An include guard makes a second inclusion harmless. Give `uart.h` its own guard and include `<stdint.h>` there so `uint64_t` is always available.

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

### 02 · Give each source file the headers it uses

**kernel.c** · Replace `#include "kprintf.c"` with `#include "kprintf.h"`. Keep `<stdint.h>` and `"uart.h"`. Move `<stdarg.h>` to `kprintf.c`, where you use the macros.

**kprintf.c** · Start with the three lines below. Including your own header lets GCC check that the definition matches the prototype.

```c
#include "kprintf.h"
#include <stdarg.h>
#include "uart.h"
```

**Root Makefile** · Add `kprintf.h` to the prerequisites of `kernel8.elf`. In the GCC command, change `boot.S kernel.c` to `boot.S kernel.c kprintf.c`. Update the old comment. Keep the UART definitions in `kernel.c` for this exercise. Adding `uart.c` would duplicate them.

### 03 · Check both headers and rebuild

```bash
aarch64-linux-gnu-gcc -ffreestanding -fsyntax-only -x c kprintf.h
aarch64-linux-gnu-gcc -ffreestanding -fsyntax-only -x c uart.h
make -B run
```

Expect two silent checks and unchanged output. Your headers define the kernel API. The freestanding headers `<stdint.h>` and `<stdarg.h>` work with `-nostdlib` and require no libc here.

[Original kprintf.h](https://github.com/shadowfight501/Rasp-pi/blob/c0cb642c9af1914a6550772e62d23858b0376763/kprintf.h) · [Original uart.h](https://github.com/shadowfight501/Rasp-pi/blob/c0cb642c9af1914a6550772e62d23858b0376763/uart.h) · [GCC · header guards](https://gcc.gnu.org/onlinedocs/cpp/Once-Only-Headers.html) · [Freestanding C](https://gcc.gnu.org/onlinedocs/gcc/Standards.html)
