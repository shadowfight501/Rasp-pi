# Makefile and GDB with QEMU

For Osher · [Rasp-pi](https://github.com/shadowfight501/Rasp-pi) · QEMU raspi3b · AArch64

Osher, start with the kernel you already wrote. Your first goal is to stop at `boot.S`, step into C and see the stack pointer before the first line of output. You can do this before writing any SD code.

### 01 · Install the tools once

Open a Bash terminal on Debian or Ubuntu. Start in the **repository root**, the directory containing `boot.S`, `kernel.c` and `Makefile`.

```bash
sudo apt update
sudo apt install make gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu \
    python3 qemu-system-arm gdb-multiarch
qemu-system-aarch64 -machine help | grep raspi3b
```

Look for `raspi3b`. Run `make run` to build `kernel8.img` and start QEMU. Your current code prints `plain text` and its formatting tests. Stop QEMU with **Ctrl+C** before debugging.

### 02 · Stop at the first instruction

Open a second terminal in the same directory. Keep both open. Run the first command and wait for QEMU to start before running the second.

| Bash command | Where | What happens |
| --- | --- | --- |
| `make debug` | Terminal 1 | QEMU waits silently for the debugger. |
| `make gdb` | Terminal 2 | GDB connects and stops at _start in boot.S. |

Both builds use `-O0 -g`. GCC disables optimization and records which instructions belong to each source line. QEMU runs the raw image. GDB reads this map from `kernel8.elf` and stops at `0x80000`. Wait for `(gdb)` in terminal 2.

### 03 · Follow the call into C

```gdb
x/i $pc
thbreak kernel_main
continue
info registers pc sp
```

The first command shows the instruction at the program counter. The next two run to a one-time breakpoint in `kernel_main`. Check the stack pointer `sp`. Your assembly set it to `0x80000`. A C function may move it down to reserve space.

**Stay here for the next exercise.** To end a session instead, type `detach` in GDB so the kernel can print in terminal 1. Then type `quit` in GDB and press **Ctrl+C** in terminal 1 to stop QEMU.

[Root Makefile](https://github.com/shadowfight501/Rasp-pi/blob/main/Makefile) · [Debugger setup](https://github.com/shadowfight501/Rasp-pi/blob/main/debug.mk) · [QEMU GDB server](https://www.qemu.org/docs/master/system/gdb.html)

## Step through C source code

Start at the first `kprintf` call in the **root project**. At `(gdb)`, enter one command at a time. The highlighted source line is usually the next one to execute.

### 01 · See the source and step into the call

Use `layout src` for C, `layout split` for C and assembly, or `tui disable` for plain text. The `list` command shows nearby lines.

```gdb
list
step
info args
x/s fmt
```

At the call, `step` enters `kprintf`. The argument `fmt` points to a string. Read it with `x/s fmt`. Expect `"plain text\n"` at an address that can vary.

### 02 · Find out who called this function

```gdb
bt
up
down
```

`bt` shows the call stack. Frame 0 is `kprintf`. Use `up` to inspect frame 1, its caller `kernel_main`, then `down` to return. The CPU stays paused.

### 03 · Catch the first character in the loop

Find the `if` that tests `fmt[i]` inside the loop. It is line 9 in the linked revision of `kprintf.c`. If your file has changed, use `list kprintf` and substitute the new line number.

```gdb
tbreak kprintf.c:9
continue
info locals
print i
p/c fmt[i]
next
finish
```

At the temporary breakpoint, look for `i = 0` and `112 'p'`. The `next` command moves to the next source line, stepping over any calls on the current line. `finish` runs the rest of this function. Terminal 1 should print `plain text`.

**Stay in GDB.** The next call in `kernel_main` prints 42 and 255. Use it for the next exercise.

[kprintf.c · example](https://github.com/shadowfight501/Rasp-pi/blob/c6557521c8ac490b1b41fb952d9041d5a2086034/kprintf.c#L5-L9) · [Source stepping](https://sourceware.org/gdb/current/onlinedocs/gdb.html/Continuing-and-Stepping.html) · [Terminal layouts](https://sourceware.org/gdb/current/onlinedocs/gdb.html/TUI-Commands.html)

## Catch the missing hex digit

Your second test passes 255 to `%x`. You expect two Fs, but the terminal shows only one. Use the debugger to find out whether the value changes before it reaches the formatting loop.

### 01 · Check the input at the function boundary

Start at the second call in `kernel_main` or at `_start` with the original tests in place.

```gdb
thbreak uart_puthex
continue
p/x n
bt 3
```

You should see `0xff`. Read the three frames from the top. The argument reached `uart_puthex` intact, so look at how the loop selects digits.

```text
#0  uart_puthex (n=255)
#1  kprintf
#2  kernel_main
```

### 02 · Stop only when the shift reaches four

Find the assignment to `digit` in the root `kernel.c`. It is line 29 in the linked revision. Set a conditional breakpoint there to skip the early iterations.

```gdb
tbreak kernel.c:29 if shift == 4
continue
info locals
p/x (n >> shift) & 15
next
print digit
print shift
```

The expression gives `0xf`. After the assignment, `digit` should be 15. Predict the next value of `shift`. Will the loop select the last four bits of `n`?

### 03 · Check your prediction

Use `next` to step over the decrement, then `print shift`. Follow the next few lines. When control reaches the loop test, compare the value you see with the condition in the source.

Use `finish` to return to `kprintf`. Type `detach` and `quit`, then press **Ctrl+C** in terminal 1. After editing `kernel.c`, run `make run` from the root and check whether 255 prints with both Fs.

[kernel.c · example](https://github.com/shadowfight501/Rasp-pi/blob/c6557521c8ac490b1b41fb952d9041d5a2086034/kernel.c#L23-L37) · [Breakpoint conditions](https://sourceware.org/gdb/current/onlinedocs/gdb.html/Conditions.html) · [Inspecting frames](https://sourceware.org/gdb/current/onlinedocs/gdb.html/Frames.html)

## Build the SD lab in stages

Use `cd sd-lab` from the repository root, then run `make help`. This folder starts with build rules. You write the source files as you go. The original kernel stays in the parent directory.

### 01 · Choose a target for the files you have

**Loader.** Prepare `start.S`, `loader.c`, `loader.ld` and `sd.c`. You can leave `sd.c` empty while testing the first print. **Kernel.** Prepare `kernel.S`, `kernel.c` and `kernel.ld`. **Card.** Write `mkcard.py` to pack the kernel into a raw SD image.

| Inside sd-lab | Result |
| --- | --- |
| `make loader` | Build bootloader.elf and bootloader.img. |
| `make run-loader` | Build and boot the loader alone, without the SD image. |
| `make kernel` | Build kernel.elf and kernel.img independently. |
| `make check` | Check both entry points, kernel size, tag, branch and greeting. |
| `make card` | Run mkcard.py when needed to generate the 64 MiB sd.img. |
| `make inspect` | Show all four MBR entries, the signature and bytes at LBA 2048. |
| `make` | Build the loader, kernel and card without starting QEMU. |
| `make run` | Start the loader with the SD card attached. |
| `make trace` | Boot and log SD commands, including both CMD17 reads. |
| `make clean` | Remove generated files, including sd.img. Keep your sources. |

From the **root**, `make sd-help` lists the lab commands, `make sd` builds the lab and `make sd-run` boots it. The root command `make run` still starts the original kernel.

### 02 · Read one Makefile rule

A target names the file to build. The prerequisites after the colon tell Make which files it depends on. The indented recipe runs if the target is missing or a prerequisite is newer.

```makefile
entry.o: kernel.S Makefile
	$(CC) $(CFLAGS) -c $< -o $@
```

`$<` is the first prerequisite, `kernel.S`. `$@` is the target, `entry.o`. This keeps the assembly separate from `kernel.c`, which produces `kernel.o`. Start actual recipe lines with a **Tab**.

Try `make -Bn kernel`. The `-B` flag requests a full rebuild and `-n` prints the commands without running them. Find the two compiler calls, the linker and `objcopy`.

[SD Makefile](https://github.com/shadowfight501/Rasp-pi/blob/main/sd-lab/Makefile) · [SD boot lab instructions](https://github.com/shadowfight501/Rasp-pi/blob/main/docs/Osher-ARM64-SD-Boot.md)

## Step from loader to kernel

Open two terminals **inside `sd-lab`**. Start terminal 1 first. Both modes stop at the loader’s `_start` at `0x80000`.

| Stage | Terminal 1 | Terminal 2 |
| --- | --- | --- |
| Loader alone | `make debug-loader` | `make gdb-loader` |
| Full SD boot | `make debug` | `make gdb` |

### 01 · Choose a breakpoint for the stage you reached

**Loader alone.** Type `thbreak loader_main` and `continue`. Use `layout src` and `next` to follow your C statements. End the session before trying a full boot.

**Full SD boot.** GDB reads symbols from both ELF files. QEMU starts only `bootloader.img`. Your loader reads the kernel from the card. Call the jump routine `enter_kernel` as in the lab.

### 02 · Inspect the bytes before executing them

```gdb
display/i $pc
thbreak *enter_kernel
continue
info registers pc x0 sp
x/8bx 0x100000
```

The first command prints the next instruction at each stop. The last command shows eight bytes of RAM. Expect `x0 = 0x100000` and the following bytes. The first four encode a branch and the final four spell `KRN1`.

```text
02 00 00 14   4b 52 4e 31
```

### 03 · Watch the exact instruction that hands over control

Use `si` until the next instruction is `br x0`. **One more `si` transfers control to the kernel.** Compare the program counter before and after each step.

| Next instruction | What one si should do |
| --- | --- |
| `br x0` | The PC becomes 0x100000, the first instruction of kernel.S. |
| `b entry` | The PC becomes 0x100008, skipping the four marker bytes. |

Type `thbreak kernel_main`, then `continue` to return to C source. Type `detach` to let the greeting print, `quit` to leave GDB, then press **Ctrl+C** in terminal 1.

[SD boot walkthrough](https://github.com/shadowfight501/Rasp-pi/blob/main/docs/Osher-ARM64-SD-Boot.md) · [GDB memory formats](https://sourceware.org/gdb/current/onlinedocs/gdb.html/Memory.html) · [Symbol files](https://sourceware.org/gdb/current/onlinedocs/gdb.html/Files.html)

## Debugger quick reference

At the `(gdb)` prompt, use `continue` to resume QEMU after a stop.

### 01 · Move through code

| GDB command | Effect |
| --- | --- |
| break kernel_main | Stop every time kernel_main is reached. |
| tbreak kernel.c:29 | Stop once at this source line. Adjust the number after edits. |
| `info breakpoints` | List breakpoint numbers, locations and conditions. |
| `delete 2` | Remove breakpoint 2 if that is the one you want to clear. |
| `step (s)` | Follow the next C line, entering a called function if possible. |
| `next (n)` | Advance by a C line, stepping over a call. |
| `finish` | Resume until the current function returns. |
| `si` | Execute one machine instruction, including a branch. |
| `ni` | Advance one instruction, stepping over a function call. |

### 02 · Inspect the stopped CPU

| GDB command | What to look at |
| --- | --- |
| `list` | Source around the current position or the next lines. |
| `info args` | Parameters in the selected stack frame. |
| `info locals` | Local variables in the selected frame. |
| `p/x n` | Value of n in hexadecimal, when n is in scope. |
| `x/4i $pc` | Four instructions starting at the program counter. |
| `layout asm` | Assembly above the prompt. Follow with layout regs for registers. |
| `info threads` | The emulated CPU cores. An asterisk marks the selected core. |

### 03 · Get unstuck

**Connection refused or port busy.** Start `make debug` first. To change ports for a full boot, use `make debug GDB_PORT=1235` and `make gdb GDB_PORT=1235` in the same folder.

**Stale lines.** Stop both programs. Rebuild with `make -B debug`, then reconnect with `make gdb`. Check for `-O0 -g`. The root build uses UART functions in `kernel.c`.

**No prompt after continue.** Press **Ctrl+C in GDB**, then try `x/i $pc` and `bt`. A wait loop after printing is normal. The stack trace may stop at `boot.S` because it lacks unwind information.

[Breakpoints](https://sourceware.org/gdb/current/onlinedocs/gdb.html/Set-Breaks.html) · [GDB manual](https://sourceware.org/gdb/current/onlinedocs/gdb.html/) · [QEMU server](https://www.qemu.org/docs/master/system/gdb.html)
