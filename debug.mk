# Start "make debug" first, then "make gdb" in a second terminal here.
# Both QEMU entry images start at 0x80000. Keep the GDB stub local.
GDB ?= gdb-multiarch
GDB_PORT ?= 1234
GDB_ADDR := 127.0.0.1:$(GDB_PORT)
QEMU_DEBUG := -S -gdb tcp:$(GDB_ADDR)

# Attach to the running build. Relinking here could put symbols out of sync.
.PHONY: gdb
gdb:
	@test -f $(DEBUG_ELF) || { echo "Start make debug in this directory first."; exit 1; }
	$(GDB) -q $(DEBUG_ELF) $(GDB_SYMBOLS) \
	    -ex 'target remote $(GDB_ADDR)' \
	    -ex 'thbreak *0x80000' -ex 'continue'
