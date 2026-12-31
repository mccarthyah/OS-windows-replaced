# OS-windows-replaced build system
# Produces build/os.img (1.44MB FAT12 boot floppy) and build/os.iso (El Torito).

CC      := gcc
LD      := ld
PY      := python3
CFLAGS  := -Wno-cast-function-type -m32 -ffreestanding -fno-pic -fno-stack-protector -fno-builtin -O2 \
           -Wall -Wextra -Wno-unused-parameter -Wno-unused-variable \
           -Wno-unused-but-set-variable -Wno-sign-compare -Wno-unused-function \
           -Wno-address-of-packed-member -Ikernel
ASFLAGS := -m32
LDFLAGS := -m elf_i386 -T kernel/kernel.ld -nostdlib

BUILD   := build
KOBJS   := $(BUILD)/entry.o $(BUILD)/isr.o $(BUILD)/switch.o \
           $(BUILD)/kmain.o $(BUILD)/video.o $(BUILD)/serial.o \
           $(BUILD)/idt.o $(BUILD)/kbd.o $(BUILD)/net.o $(BUILD)/thread.o \
           $(BUILD)/fs.o $(BUILD)/msg.o $(BUILD)/gui.o $(BUILD)/win32.o $(BUILD)/win32w.o \
           $(BUILD)/winapi_exports.o $(BUILD)/interp.o

APPS    := $(BUILD)/notepad.exe $(BUILD)/mines.exe $(BUILD)/winmine.exe
ROOTFS  := $(BUILD)/rootfs

.PHONY: all clean gen apps kernel image iso run test screenshots

TESTPY ?= /tmp/venv/bin/python

all: $(BUILD)/os.img $(BUILD)/os.iso

gen:
	$(PY) tools/gen.py

$(BUILD):
	mkdir -p $(BUILD)

# ---------------- kernel ----------------
$(BUILD)/%.o: kernel/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: kernel/%.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(KOBJS) kernel/kernel.ld
	$(LD) $(LDFLAGS) -o $@ $(KOBJS)
	@echo "kernel size:" && size $@

$(BUILD)/kernel.bin: $(BUILD)/kernel.elf
	objcopy -O binary $< $@
	$(PY) tools/pad_kernel.py $@

kernel: $(BUILD)/kernel.bin

# ---------------- apps ----------------
APP_CFLAGS := -m32 -ffreestanding -fno-pic -fno-stack-protector -fno-builtin -O2 \
              -Iapps -Wno-builtin-declaration-mismatch -Wno-implicit-function-declaration
APP_LDFLAGS := -m elf_i386 -T apps/app.ld -nostdlib --emit-relocs

$(BUILD)/crt0.o: apps/crt0.S | $(BUILD)
	$(CC) -m32 -c $< -o $@
$(BUILD)/runtime.o: apps/runtime.c | $(BUILD)
	$(CC) $(APP_CFLAGS) -c $< -o $@
$(BUILD)/iat.o: apps/gen_iat.S | $(BUILD)
	$(CC) -m32 -c $< -o $@
$(BUILD)/thunks.o: apps/gen_thunks.S | $(BUILD)
	$(CC) -m32 -c $< -o $@
$(BUILD)/notepad.o: apps/notepad.c | $(BUILD)
	$(CC) $(APP_CFLAGS) -c $< -o $@
$(BUILD)/mines.o: apps/mines.c | $(BUILD)
	$(CC) $(APP_CFLAGS) -c $< -o $@

$(BUILD)/notepad.elf: $(BUILD)/crt0.o $(BUILD)/notepad.o $(BUILD)/runtime.o $(BUILD)/iat.o $(BUILD)/thunks.o apps/app.ld
	$(LD) $(APP_LDFLAGS) -o $@ $(BUILD)/crt0.o $(BUILD)/notepad.o $(BUILD)/runtime.o $(BUILD)/iat.o $(BUILD)/thunks.o -Map $(BUILD)/notepad.map

$(BUILD)/mines.elf: $(BUILD)/crt0.o $(BUILD)/mines.o $(BUILD)/runtime.o $(BUILD)/iat.o $(BUILD)/thunks.o apps/app.ld
	$(LD) $(APP_LDFLAGS) -o $@ $(BUILD)/crt0.o $(BUILD)/mines.o $(BUILD)/runtime.o $(BUILD)/iat.o $(BUILD)/thunks.o -Map $(BUILD)/mines.map

$(BUILD)/%.exe: $(BUILD)/%.elf
	$(PY) tools/elf2pe.py $< $@ --subsystem WINDOWS

# The genuine Windows XP Minesweeper binary: shipped as-is, loaded by our PE
# loader at its own preferred base with the Unicode/GDI/resource APIs.
$(BUILD)/winmine.exe: google_drive/winmine.exe | $(BUILD)
	cp $< $@

apps: $(APPS)

# ---------------- bootloader ----------------
$(BUILD)/boot1.bin: boot/boot1.S | $(BUILD)
	$(CC) -m32 -c $< -o $(BUILD)/boot1.o
	$(LD) -m elf_i386 -Ttext 0x7C00 --oformat binary -o $@ $(BUILD)/boot1.o

$(BUILD)/boot2.bin: boot/boot2.S | $(BUILD)
	$(CC) -m32 -c $< -o $(BUILD)/boot2.o
	$(LD) -m elf_i386 -Ttext 0x8000 --oformat binary -o $@ $(BUILD)/boot2.o

# The RAM disk occupies whatever is left of the 2880-sector floppy image
# after the boot sector, stage 2, the kernel header and the kernel itself.
FAT_SECTORS = $$($(PY) -c "import os; k=os.path.getsize('$(BUILD)/kernel.bin'); print(2880 - 10 - (k + 511)//512)")

# ---------------- filesystem image ----------------
$(BUILD)/files.fat: $(APPS) $(BUILD)/kernel.bin tools/mkfat12.py | $(BUILD)
	rm -rf $(ROOTFS) && mkdir -p $(ROOTFS)
	cp $(APPS) $(ROOTFS)/
	printf 'Welcome to OS-windows-replaced!\r\n\r\nThis OS boots on x86 VMs and runs Win32-style apps.\r\nBuilt-in apps: notepad.exe and mines.exe (Minesweeper), plus the real\r\nWindows XP winmine.exe binary loaded as-is by the PE loader.\r\n\r\nDouble-click the desktop icons or use the Start menu.\r\n' > $(ROOTFS)/readme.txt
	$(PY) tools/mkfat12.py $(ROOTFS) $(BUILD)/fs_region.bin $(FAT_SECTORS)

$(BUILD)/os.img: $(BUILD)/boot1.bin $(BUILD)/boot2.bin $(BUILD)/kernel.bin $(BUILD)/files.fat tools/verify_boot.py
	$(PY) tools/mkimage.py $(BUILD)
	$(PY) tools/verify_boot.py

# ---------------- ISO ----------------
$(BUILD)/os.iso: $(BUILD)/os.img tools/mkiso.py tools/verify_iso.py
	$(PY) tools/mkiso.py $(BUILD)/os.img $@
	$(PY) tools/verify_iso.py $@

image: $(BUILD)/os.img
iso: $(BUILD)/os.iso

run: $(BUILD)/os.img
	qemu-system-i386 -drive format=raw,file=$(BUILD)/os.img,if=floppy -boot a

# Headless regression run: boot the kernel in Unicorn and drive the apps.
# Needs the Unicorn Python package (see README): TESTPY, default /tmp/venv/bin/python.
test: $(BUILD)/os.img
	$(PY) tools/verify_boot.py
	python3 tools/gen.py
	sh tools/build_test.sh
	APP=notepad.exe EMU_TIMEOUT=25 $(TESTPY) tools/run_unicorn.py | grep -q "pe_run_file -> 1"
	APP=mines.exe CLICKS="322,210,1" EMU_TIMEOUT=25 $(TESTPY) tools/run_unicorn.py | grep -q "app done, active=1"
	APP=winmine.exe CLICKS="104,165,1;232,181,2" EMU_TIMEOUT=25 $(TESTPY) tools/run_unicorn.py | grep -q "app done, active=1"
	# The real kernel binary, driven like the VM: launch winmine twice - the
	# second launch used to find the GDI memory-DC pool exhausted and paint an
	# empty playfield - and check the board is on screen.
	STOP_LOOP=60 LAUNCH_SEQ=winmine,winmine EMU_TIMEOUT=200 $(TESTPY) tools/run_kernel.py > build/kernel_run.log
	grep -q "^loops: 60" build/kernel_run.log
	$(TESTPY) tools/check_board.py build/kernel_screen.ppm
	@echo "test: all apps booted and responded"

clean:
	rm -rf $(BUILD)
