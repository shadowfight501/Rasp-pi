# 1 · Load a kernel from an SD card

For Osher · [Rasp-pi / sd-lab](https://github.com/shadowfight501/Rasp-pi/tree/main/sd-lab) · QEMU raspi3b · AArch64

Osher, your loader copies the first 512 bytes of the **kernel partition** into RAM at `0x00100000`. After checking the image, **the loader jumps to that address. The very next instruction the CPU executes belongs to your kernel.**

### 01 · Two reads, then a jump

QEMU starts only `bootloader.img`. Your loader reads two sectors from the SD card. Each sector is 512 bytes. Its number is called a logical block address (LBA).

**First read.** The loader reads sector 0, the master boot record (MBR). It looks up the kernel partition’s starting LBA, here 2048. The CPU never executes the MBR.

**Second read.** The loader copies sector 2048 into RAM at `0x00100000`. This sector holds the entire kernel. The CPU is still running the loader until it executes `br x0` with that address in `x0`.

```text
Last loader instruction     br x0      Jump to 0x00100000
First kernel instruction    b entry    Skip the tag at offset 4
```

The kernel sets up its stack and calls `kernel_main`, which prints `Hello from kernel` over PL011.

### 02 · Keep disk locations separate from RAM addresses

| Location | Meaning |
| --- | --- |
| SD sector 0 | The MBR holds four partition records and a signature. |
| SD sector 2048 | First sector of the kernel partition in this example. |
| RAM 0x00080000 | Loader entry point. Its stack grows down from here. |
| RAM 0x00100000 | Kernel entry point. Its stack grows down into the gap. |

Sector 2048 starts at byte `2048 × 512 = 0x100000` on disk. That happens to match the RAM address. Move the sector later and watch which number changes.

### 03 · Open the SD lab

From the repository root on Debian or Ubuntu, enter the supplied `sd-lab` folder. The Makefile is ready. You write the source files there as you work through the steps.

```bash
sudo apt update
sudo apt install make gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu \
    python3 qemu-system-arm
cd sd-lab
make help
```

**Scope**  ·  Use ordinary image files only. This QEMU card has no filesystem. On a physical Pi 3, the firmware normally needs a separate FAT boot partition for the loader. See page 8 before trying hardware.

## 2 · Build two independent images

Give each program its own `_start` and linker script. Link each image separately. The kernel cannot rely on addresses of functions in the loader.

### 01 · Write the loader entry point

In `start.S` use an executable `.text.boot` section. Mask interrupts, use `MPIDR_EL1` as in your original code and park the other cores. On core 0 set `sp` to `0x80000`. Clear `.bss` in 8-byte steps before calling `loader_main`. If it returns, wait in a `wfe` loop.

In `loader.ld` set `ENTRY(_start)`. Begin at `0x80000`. Keep `.text.boot` first, then place the other code and read-only data. Align the writable area to `0x10000`. Define 8-byte-aligned bounds around `.bss`. Keep the loader below `0xF0000` to leave room for the kernel stack.

Start `loader.c` with a single print of `loader: start` and a wait loop. Use the PL011 routine from your first project, with the data register at `0x3F201000` and flag bit 5 at `0x3F201018`. Give both programs their own compiled copy.

### 02 · Give the kernel a recognizable first eight bytes

In `kernel.S` put the following at the very beginning of `.text.boot`. Export `_start`. The branch skips the four bytes of text so the CPU executes instructions at offset 8.

```asm
_start:
    b entry
    .ascii "KRN1"
entry:
    // Set sp to 0x100000 using a temporary register.
    // Call kernel_main and park if it ever returns.
```

In `kernel.c` write `kernel_main` to print `Hello from kernel` with a CR/LF ending and wait forever. Use no zero-initialized globals in this tiny kernel. Keep the greeting out of the loader.

In `kernel.ld` place `_start` at `0x100000`. Keep `.text.boot` first, followed by other text and constants. Reject an image larger than 512 bytes. The extra space in the sector will be zero-filled by your image builder.

### 03 · Know what to inspect

```text
Offset 0   02 00 00 14    b entry   (skip to offset 8)
Offset 4   4B 52 4E 31    KRN1      (format marker)
Offset 8   ...            kernel startup instructions
```

**Checkpoint**  ·  The kernel begins with a branch. A blank sector must fail the marker check. The marker only catches simple mistakes. Use your own trusted local images.

## 3 · Build and check both images

Run these commands in `sd-lab`. The Makefile handles compiling, linking and converting each ELF file to a raw image. You can build the loader and kernel independently.

### 01 · Start the loader on its own

Prepare `start.S`, `loader.c` and `loader.ld` from step 2. Create `sd.c` for the card driver. You can leave it empty while the loader only prints a line and waits.

```bash
make loader
make run-loader
```

The first command builds `bootloader.elf` and `bootloader.img`. The second starts QEMU without attaching your SD image. Look for `loader: start` and press **Ctrl+C**. If QEMU cannot find the board, check `qemu-system-aarch64 -machine help | grep raspi3b`.

### 02 · Build the kernel and inspect both images

Once you have written `kernel.S`, `kernel.c` and `kernel.ld`, run the next two commands. The Makefile gives the assembly file and C file separate object names, `entry.o` and `kernel.o`.

```bash
make kernel
make check
```

| Check | What to look for |
| --- | --- |
| bootloader.elf | The loader’s _start is at 0x80000. |
| kernel.elf | The kernel’s _start is at 0x100000. |
| kernel.img | At most 512 bytes, starting with 02 00 00 14 4B 52 4E 31. |
| Greeting | Only kernel.img contains Hello from kernel. |

**Checkpoint**  ·  No SD card is needed yet. To step through the loader with GDB, see step 9.

### 03 · See what Make does for you

```bash
make -Bn kernel
```

The `-B` flag requests a full rebuild. The `-n` flag prints the commands without running them. Find the two compiler calls, the linker command that reads `kernel.ld` and the `objcopy` command that produces `kernel.img`.

Use `make clean` to remove generated files, including `sd.img`. Your sources stay in place. If you change compilers, clean first and set the prefix, for example `export CROSS=aarch64-none-elf-`.

## 4 · Make the raw SD image

Write `mkcard.py` to read `kernel.img` and create a regular file called `sd.img`. Make runs this script when the kernel or script changes. Never open a disk or block device.

### 01 · Lay out a 64 MiB card

Use Python’s `bytearray` for a zero-filled 512-byte MBR. The card has `131072` sectors. Reserve the first sector for the MBR and put one raw kernel sector at LBA 2048. Leave the gap empty. You need no directory, filename or filesystem on the card.

| Byte offset | Size | Value to write |
| --- | --- | --- |
| 0 through 445 | 446 bytes | Leave zero. No ARM code runs here. |
| 446 + 4 | 1 byte | 0xDA, our choice for the raw partition type. |
| 446 + 8 | 4 bytes | 2048, the first LBA, little-endian. |
| 446 + 12 | 4 bytes | 1, the partition length in sectors. |
| 462 through 509 | 48 bytes | Three more partition slots. Leave them empty. |
| 510 and 511 | 2 bytes | 55 AA in that order, in hexadecimal. |

### 02 · Write the bytes in order

Read `kernel.img` as bytes. Reject anything over 512 bytes or missing `KRN1` at offset 4. For the two integer fields use `struct.pack_into` with format `<II`. The angle bracket selects little-endian order. The two unsigned integers occupy eight bytes.

```text
create a fresh sd.img and set its length to 64 × 1024 × 1024
write the 512-byte MBR at file offset 0
seek to first_LBA × 512 and write the zero-padded kernel
```

### 03 · Check the card before debugging the driver

```bash
make card
make inspect
```

Check these bytes. Use `make run` from now on to boot with the card attached.

```text
00 00 00 00 da 00 00 00 00 08 00 00 01 00 00 00
55 aa
02 00 00 14 4b 52 4e 31
```

**Checkpoint**  ·  `00 08 00 00` means 2048. If the last line is zero, check your seek offset.

[Legacy MBR layout and partition fields · UEFI §5.2](https://uefi.org/specs/UEFI/2.10/05_GUID_Partition_Table_Format.html)

## 5 · Bring up the SD controller

The CPU talks to a controller using memory-mapped registers. The controller sends commands to the card. Start in `sd.c` with one 32-bit volatile read and write helper. Use aligned word accesses at `0x3F300000 + offset` on QEMU’s Pi 3.

### 01 · Map the registers you need

| Offset | Register | Purpose |
| --- | --- | --- |
| 0x04 | BLKSIZECNT | Block count in the high half and block size below. |
| 0x08 / 0x0C | ARG1 / CMDTM | Write the argument first. CMDTM starts the command. |
| 0x10 | RESP0 | First response word from the card. |
| 0x20 | DATA | Read this same address 128 times for one sector. |
| 0x24 | STATUS | Bits 0 and 1 indicate busy command and data lines. |
| 0x2C | CONTROL1 | Reset the host and configure the clock. |
| 0x30 | INTERRUPT | Pending events. Write a one to clear a bit. |
| 0x34 / 0x38 | IRPT_MASK / IRPT_EN | Status enables and interrupt delivery to the CPU. |

### 02 · Reset and enable the clock

Write `1 << 24` to CONTROL1, then wait for that bit to clear. Write `0x000E8001` to set a timeout field of 14, a divider field of 128 and the internal clock enable. Wait for bit 1 to become set. Set bit 2 while preserving the other bits to enable the SD clock.

Set IRPT_EN to `0` because you will poll. Set IRPT_MASK to `0x01FF8023` to latch completion, read-ready and error events. Clear old events by writing `0xFFFFFFFF` to INTERRUPT. These settings target the QEMU model.

### 03 · Build two small helpers

**wait_event(bit)**  ·  Read INTERRUPT in a bounded loop. Fail on `irq & 0xFFFF8000u`. When the requested bit arrives, write just that bit back. Clearing every bit here could lose a read-ready event that arrived with command completion.

**command(n, arg, flags)**  ·  Wait until `(STATUS & 3) == 0`. Clear stale events, write ARG1, then write `(n << 24) | flags` to CMDTM. Wait for CMD_DONE (bit 0) and return RESP0. Ignore it for commands with no response.

**Checkpoint**  ·  Give each wait a limit, for example one million polls in QEMU. On failure print the command number and INTERRUPT value, then halt. Test CMD0 before adding the other commands.

[BCM2835 ARM Peripherals · chapter 5, EMMC](https://datasheets.raspberrypi.com/bcm2835/bcm2835-peripherals.pdf)

## 6 · Ask the SD card to get ready

Put the card into transfer state. Call `command` in this order from `sd_init`. The flags below occupy the low 24 bits of CMDTM. Add the command number in the high byte only once.

### 01 · Identify and select the card

| Command | ARG1 | Flags | What to do next |
| --- | --- | --- | --- |
| CMD0 | 0 | 0x000000 | Reset to idle. No response. |
| CMD8 | 0x1AA | 0x1A0000 | Check the low 12 reply bits equal 0x1AA. |
| CMD55 | 0 | 0x1A0000 | Prefix each application command. |
| ACMD41 | 0x40FF8000 | 0x020000 | Save the returned OCR word. |
| CMD2 | 0 | 0x090000 | Request the long card identifier. |
| CMD3 | 0 | 0x1A0000 | Keep RESP0 & 0xFFFF0000 as the RCA field. |
| CMD7 | RCA field | 0x1B0000 | Select the card. Also wait for DATA_DONE. |
| CMD16 | 512 | 0x1A0000 | Only for byte-addressed cards. |

For **ACMD41**, send CMD55 and then CMD41. If bit 31 of the operating conditions register (OCR) is clear, repeat the pair. Stop with an error after 1,000 attempts. Once ready, save bit 30 before CMD2. Reject a zero relative card address (RCA) after CMD3.

For **CMD7**, DATA_DONE is bit 1 in INTERRUPT. It signals that the busy response is over. Keep the RCA in the high half of ARG1 exactly as returned by CMD3.

### 02 · Understand the flags

For a normal short reply, `0x1A0000` sets a 48-bit response (bits 17:16 equal 2), CRC checking (bit 19) and command index checking (bit 20). ACMD41 has a different reply without those checks. CMD2 needs a 136-bit reply. CMD7 has a busy phase.

### 03 · Choose the correct address unit

```text
OCR bit 30 clear    byte addressing     CMD17 argument = LBA × 512
OCR bit 30 set      block addressing    CMD17 argument = LBA
```

**Checkpoint**  ·  Your 64 MiB QEMU card should use byte addressing. Print `loader: SD byte mode`. If you skip the multiplication, reading sector 0 can still succeed. Why?

[SD Association · Physical Layer Simplified Specification](https://www.sdcard.org/downloads/pls/)

## 7 · Read two sectors and jump

Use a single function for both transfers. The first call tells you where to read. The second supplies the instructions your CPU will execute.

### 01 · Implement read_sector(lba, destination)

Use an aligned destination with room for 128 words. Set BLKSIZECNT to `0x00010200` for one block of 512 bytes. Send CMD17 with the argument from step 6 and flags `0x3A0010`. That adds data present (bit 21) and read direction (bit 4) to the short response flags.

Stop on a failed status reply, for example if `RESP0 & 0xFDFFE008u`. Wait for READ_RDY (bit 5). Read DATA exactly 128 times, advancing only the destination. Wait for DATA_DONE (bit 1). Use your event helper so every wait has a timeout.

### 02 · Find the kernel without hardcoding its sector

Read LBA 0 into an aligned `uint32_t mbr[128]`. Inspect it through a byte pointer. Check `55 AA` at offsets 510 and 511. Stop on a bad signature. Scan the four records and collect exactly one matching partition.

```text
for i from 0 through 3:
    p = start of MBR + 446 + 16 × i
    skip this record unless byte p[4] equals 0xDA
    start = little-endian 32-bit value at p + 8
    count = little-endian 32-bit value at p + 12
```

Decode each integer byte by byte, casting to `uint32_t` before shifting. The first LBA field starts at byte 454, which is unaligned. Reject a missing or duplicate match. Require `0 < start < 131072` and then `0 < count <= 131072 - start`. This order avoids overflow.

### 03 · Transfer control to the kernel

Print the starting LBA. Read that sector into RAM at `0x100000`. Check bytes 4 through 7 for `KRN1`. If they differ, print `STOP: bad kernel tag` and halt. Otherwise print the jump address. Pass the address in `x0` to an assembly routine named `enter_kernel`. Export it with `.global enter_kernel`.

```text
dsb sy      finish the stores to RAM
ic iallu    invalidate instructions cached on this core
dsb sy      wait for completion
isb         synchronize instruction fetch
br x0       jump to the first byte of the kernel
```

**Checkpoint**  ·  Branch to offset 0, where the kernel jumps over its tag. This lab leaves the MMU and data cache off. With a write-back data cache you also need to clean the newly written code before invalidating instructions.

## 8 · Prove the kernel came from SD

Inside `sd-lab`, use the command below. Make rebuilds changed files and repacks the SD image when needed. QEMU starts only `bootloader.img` and attaches `sd.img` as the card.

```bash
make run
```

From the repository root, use `make sd` to build everything or `make sd-run` to build and boot. The original `make run` at the root still starts your earlier project.

### 01 · Read the terminal from top to bottom

```text
loader: start
loader: SD byte mode
loader: kernel LBA 0x00000800
loader: jump 0x00100000
Hello from kernel
```

Press **Ctrl+C** to stop. Run `make trace` inside `sd-lab` to see disk commands if QEMU supports the `sdhci_send_command` event. Look for two CMD17 requests, first `0x00000000`, then `0x00100000` in byte mode.

### 02 · Keep the loader unchanged for three experiments

**Move the kernel.** Regenerate the card with the raw entry in slot 3 at LBA 4096. Leave the old slot and old sector empty. Use `make inspect LBA=4096` to examine the new location. Boot again and expect LBA `0x00001000` and the same greeting. The second CMD17 argument becomes `0x00200000`. The jump still goes to `0x00100000`.

**Remove the kernel.** Keep a valid MBR but fill the kernel sector with zeros. Expect a tag error. You should see neither the jump line nor the greeting. Restore the working image afterwards.

**Change the message.** Edit the greeting in `kernel.c` and use `make run` again. If you see the new words with the same loader, you have proved where the code came from.

### 03 · Know where the experiment ends

This is a QEMU lab. A real Pi 3 normally loads your first image from a FAT firmware partition. Its raw kernel partition can still have no filesystem. A board also needs the correct GPIO routing, PL011 setup, SD clock and power-up delays. This SD image alone cannot start a physical Pi.

**Reference run**  ·  QEMU 11.1.4, raspi3b, AArch64 ELF GCC 16.2. The Makefile defaults to the Linux cross compiler. Hardware was not tested.

[QEMU Pi models](https://www.qemu.org/docs/master/system/arm/raspi.html) · [QEMU SD model](https://github.com/qemu/qemu/blob/master/hw/sd/sd.c) · [Raspberry Pi boot sequence](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html#boot-sequence)

## 9 · Step into the kernel with GDB

Osher, I recommend **GDB Multiarch**. It connects to QEMU’s built-in GDB server. You can pause the CPU before your first print, inspect the bytes that arrived from SD and step across the jump into the kernel.

### 01 · Open two terminals in the same directory

On Debian or Ubuntu, install the debugger once with `sudo apt install gdb-multiarch`. Choose one row below. Start QEMU in terminal 1. It waits silently. Then start GDB in terminal 2.

| What to debug | Directory | Terminal 1 | Terminal 2 |
| --- | --- | --- | --- |
| Original kernel | Repository root | make debug | make gdb |
| Loader only | sd-lab | make debug-loader | make gdb-loader |
| Full SD boot | sd-lab | make debug | make gdb |

GDB connects to `127.0.0.1:1234` and stops at `0x80000`. Try `x/i $pc` to see the next instruction. For the original kernel, type `thbreak kernel_main` and then `continue`. For the loader alone, use `thbreak loader_main` instead.

### 02 · Pause before the jump during a full SD boot

Use the last row above. GDB reads symbols from both ELF files. Your loader still has to read the kernel from the SD card. Enter these commands at the `(gdb)` prompt.

```gdb
display/i $pc
thbreak *enter_kernel
continue
info registers pc x0 sp
x/8bx 0x100000
```

The temporary breakpoint stops you at the assembly routine from step 7. Check that `x0` is `0x100000`. The eight bytes at that address should be `02 00 00 14 4b 52 4e 31`. The final four spell `KRN1`.

### 03 · Watch the next instruction change

Type `si` to step one instruction at a time until GDB shows `br x0`. That instruction is about to run. **Type `si` once more.** You should now be in `kernel.S` at `0x100000`. One more `si` skips the tag and lands at `0x100008`.

**Live view**  ·  Type `layout asm`, then `layout regs` to watch instructions and registers together as you step. Use `tui disable` to return to the plain prompt.

Use `thbreak kernel_main` and `continue` to stop in C. Type `detach` to let the kernel print, then `quit` to leave GDB. Press **Ctrl+C** in terminal 1 to stop QEMU.

[QEMU GDB server](https://www.qemu.org/docs/master/system/gdb.html) · [GDB breakpoints](https://sourceware.org/gdb/current/onlinedocs/gdb.html/Set-Breaks.html) · [GDB terminal views](https://sourceware.org/gdb/current/onlinedocs/gdb.html/TUI-Commands.html) · [Debian package](https://packages.debian.org/stable/gdb-multiarch)
