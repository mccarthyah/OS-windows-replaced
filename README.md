# OS-windows-replaced

A from-scratch 32-bit x86 hobby operating system that boots on a stock x86 VM
(QEMU / VirtualBox / Bochs), brings up a graphical desktop, and runs
**Win32 PE32 executables** — the bundled Notepad and Minesweeper, and the
genuine **Windows XP `winmine.exe`** binary from Drive, unmodified.

![Notepad](docs/screenshots/notepad.png)

## What it does

* **Boots from a 1.44 MB floppy image** (`build/os.img`) or an **El Torito
  bootable ISO** (`build/os.iso`), no GRUB needed — everything is a hand-written
  two-stage bootloader.
* **Graphical desktop**: 640x480 (or 800x600 / 1024x768 via VBE), 32-bit
  linear framebuffer, taskbar, Start menu, desktop icons, draggable windows,
  buttons, edit controls, message boxes, mouse cursor, live clock.
* **FAT12 ramdisk** built into the boot image holding the apps (`notepad.exe`,
  `mines.exe`, `readme.txt`).
* **Win32-style API layer** — ~110 `kernel32`/`user32`/`gdi32` functions
  (windows, messages, GDI drawing, files, memory, strings, timers, ...)
  exported to apps as a normal **PE32 import table** (`KERNEL32.DLL`,
  `USER32.DLL`, `GDI32.DLL`).
* **PE32 loader + 32-bit x86 interpreter** (`kernel/interp.c`): apps are real
  PE32 files with real import directories, but their instructions are executed
  by an in-kernel interpreter rather than natively, so a malformed app can
  never crash the kernel.
* **Working apps**: Notepad (loads `readme.txt`, edit control, buttons, About
  dialog, New/Open/Save) and Minesweeper (9x9, 10 mines, first-click safe,
  flood-fill reveal, flags with right click, New Game).
* **The real Windows XP Minesweeper** (`google_drive/winmine.exe`, a 119 KB
  Unicode PE32 built by Microsoft) runs unmodified on top of the same
  interpreter: its own PE loader path, its own resource sets (4-bit colour
  bitmap sprites for the tiles, LED digits and smiley), its INI/registry
  settings and its WinSock-free message loop all work. Left click reveals
  cells (1/2/3 in blue/green/red), right click plants flags and decrements the
  mine counter, and the timer counts up.

![Windows XP winmine.exe running on OS-windows-replaced](docs/screenshots/winmine.png)

## Building

Requirements: `gcc` with `-m32` support, GNU `ld`, `objcopy`, `python3`.
No external libraries.

```sh
make            # builds build/os.img (floppy) and build/os.iso (CD)
```

Generated artifacts:

| File | Size | What it is |
|---|---|---|
| `build/os.img` | 1,474,560 B | 1.44 MB FAT12 floppy image, bootable |
| `build/os.iso` | ~1.5 MB | El Torito bootable CD-ROM image (floppy emulation) |
| `build/notepad.exe` | 9.7 KB | PE32 Win32 app (bundled in the image) |
| `build/mines.exe` | 13.8 KB | PE32 Win32 app (bundled in the image) |
| `build/winmine.exe` | 117 KB | The real Windows XP Minesweeper (bundled in the image) |

## Downloading the images without building

CI builds the images on every push and publishes them as workflow artifacts:

* go to **Actions -> build -> latest run -> Artifacts -> `os-images`**
  (or use the badge link below), which contains `os.img` and `os.iso`.

[![build](https://github.com/mccarthyah/OS-windows-replaced/actions/workflows/build.yml/badge.svg?branch=arena%2F3c3b63b1-os-windows-replaced)](https://github.com/mccarthyah/OS-windows-replaced/actions/workflows/build.yml)

The `os-images` artifact is a zip holding the bootable floppy image and the
El Torito ISO.  If you would rather have them attached directly to a release
page, publish a release on GitHub (`Actions -> build` also has a `release`
job): the same workflow re-builds the images and uploads them as release
assets.

To build them yourself instead, see [Building](#building).

## Running

```sh
# floppy boot
qemu-system-i386 -drive format=raw,file=build/os.img,if=floppy -boot a
# or as a CD
qemu-system-i386 -cdrom build/os.iso -boot d
# VirtualBox / Bochs: attach build/os.img as a floppy or build/os.iso as a CD
```

`make run` does the QEMU floppy command for you.

Click the desktop icons or use the **Start** menu to launch Notepad and
Minesweeper. In Notepad click the edit area to type; in Minesweeper click to
reveal a cell, right click to place a flag.

### Proxmox VE

The OS is a plain legacy-BIOS boot: it wants a 1.44 MB floppy (INT 13h
extensions, so SeaBIOS is fine) *or* the El Torito ISO, and it asks the VBE
BIOS for a 32bpp linear-framebuffer mode.  What it does **not** need: UEFI,
OVMF, virtio drivers, a disk controller, ACPI or networking — so keep the VM
tiny and boring.

Recommended VM settings (create it from the GUI or CLI):

| Setting | Value | Why |
|---|---|---|
| BIOS | **SeaBIOS** (default) | legacy INT 10h/13h + VBE |
| Machine | **i440fx** (default) | no UEFI/Q35 needed |
| CPU | 1 socket, 1 core, `kvm64`/`host` | the interpreter is single-threaded |
| RAM | **64 MB** | ramdisk lands at 8 MB, apps at 16 MB+ |
| Display | `std` (stdvga) or `cirrus` | both implement the VBE mode list the loader probes (1024x768/800x600/640x480x32bpp); prefer `std` |
| Disk | **none** | it boots from the floppy/ISO and keeps the filesystem in RAM |
| Network | **none** | a NIC only adds SeaBIOS PXE timeouts |
| Boot order | `a;d` (floppy, then CD) | matches the two image types |

Then attach one of the two images.

**Option A — the ISO (easiest, no `args:` needed).** Upload `build/os.iso`
to a storage that accepts ISOs (e.g. `local` -> *ISO Images* in the GUI), set
it as the VM's CD-ROM drive and boot from it:

```sh
qm set 100 --ide2 local:iso/os.iso,media=cdrom
qm set 100 --boot order=ide2
qm start 100
```

The ISO is an El Torito 1.44 MB floppy-emulation image, so the BIOS presents
it as drive A: automatically; no floppy device is required.

**Option B — the raw floppy image (`os.img`).** Proxmox has no floppy device
in its GUI/`qm` schema, so pass QEMU arguments through the VM's `args:` line.
Copy `os.img` somewhere the VM can read, e.g.
`/var/lib/vz/template/iso/os.img`, then:

```sh
qm set 100 --args "-drive file=/var/lib/vz/template/iso/os.img,if=floppy,format=raw,index=0"
qm set 100 --boot order=a
```

(Equivalently, edit `/etc/pve/qemu-server/100.conf` and add
`args: -drive file=/var/lib/vz/template/iso/os.img,if=floppy,format=raw,index=0`.
Newer QEMU also accepts the `-blockdev ... -device floppy,drive=...` form.)

Open the VM's noVNC console: you should see the two bootloader lines
(`Stage2: VBE framebuffer OK`), then the blue desktop with the Notepad /
Minesweeper / WinMine icons and the taskbar clock.  Because there is no disk,
every boot re-reads the same read-only image — nothing is persisted, which is
exactly what you want for a demo.

## Architecture

```
boot/boot1.S      512-byte MBR: loads stage 2 (LBA 1..8) to 0x8000, jumps
boot/boot2.S      e820 map, VBE mode set, loads kernel (LBA 10..) to 1 MB,
                  copies the FAT12 region to the ramdisk at 8 MB, enters PM
kernel/           freestanding C kernel (linked at 1 MB):
  entry.S idt.c kbd.c net.c serial.c video.c thread.c msg.c
  fs.c            FAT12 read-only filesystem over the ramdisk
  gui.c           window manager, GDI drawing, desktop, taskbar, input
  win32.c         Win32-style API implementations (user32/gdi32/kernel32)
  interp.c        PE32 loader + 32-bit x86 interpreter + API dispatch
  interp_ops.h    x86 instruction interpreter
  winapi_exports.c  generated export table (name -> kernel function)
apps/             Win32 apps built as freestanding ELF, then converted to PE:
  notepad.c mines.c  runtime.c crt0.S
  gen_thunks.S    `jmp *__imp_X` import thunks (generated)
  gen_iat.S       IAT slots in .idata (generated)
  include/win32_proto.h  prototypes + constants (generated)
tools/            build-time generators and image builders (all Python):
  winapi_spec.py  the API list (dll, name, signature, arg count)
  gen.py          emits the kernel export table + app thunks/IAT/prototypes
  elf2pe.py       ELF32 -> PE32 with import directory, IAT, .reloc
  mkfat12.py mkimage.py mkiso.py pad_kernel.py
  test_harness.c test_harness.ld build_test.sh run_unicorn.py  (test rig)
  run_kernel.py check_board.py  (boot the real kernel.bin under Unicorn)
```

### Boot contract

| LBA | Contents |
|---|---|
| 0 | stage 1 (512 B, ends with `0xAA55`) |
| 1..8 | stage 2 (4 KB, loaded at `0x8000`) |
| 9 | kernel header: `{'KRNL', u32 sector_count}` |
| 10..10+N-1 | kernel image (loaded at `0x100000`) |
| 10+N..2879 | FAT12 filesystem (copied to the ramdisk at `0x800000`) |

`bootinfo` is filled in by stage 2 at physical `0x600` (magic `0x4F42574F`,
framebuffer info, e820 map, kernel/ramdisk locations) and handed to the kernel
in `EBX`. It deliberately does **not** live at `0x8000`: that is where stage 2
itself is loaded from LBA 1..8, so filling it in there overwrote the code that
was doing the filling. `tools/verify_boot.py` asserts the non-overlap (plus the
VBE mode/offset contract and the heap-vs-BSS boundary) on every `make`.

### Memory map

| Range | Use |
|---|---|
| `0x00100000` | kernel image (BSS ends ~`0x443f20`) |
| `__bss_end`–`0x00800000` | kernel heap (apps' stacks, GDI buffers, files) |
| `0x00800000` | FAT12 ramdisk (1.44 MB) |
| `0x02000000` | app image loaded at its preferred PE base |
| `0x01000000` | linear framebuffer (mapped by the BIOS/VBE) |

### How a Win32 app runs

1. `pe_load()` reads the `.exe` from the FAT12 ramdisk, copies sections to its
   preferred base `0x02000000` and resolves every imported function name to the
   matching kernel function (`win32_*`), writing the addresses into the app's
   IAT.
2. The app's entry point (`_start`) is executed by the interpreter in
   `pe_run_slice()` — 200,000 instructions per kernel main-loop slice, so the
   GUI stays responsive.
3. Whenever the interpreter's EIP lands on an exported `win32_*` address, it
   reads the stdcall arguments from the app stack, calls the kernel
   implementation with the matching arity, and returns to the caller through
   the return address on the app stack.
4. `GetMessageA` / `Sleep` yield the slice when there is nothing to do.
5. The GUI layer calls back into app window procedures (`WM_PAINT`,
   `WM_LBUTTONDOWN`, ...) through `pe_call_proc()`, which enters the
   interpreter with a sentinel return address.

Apps are ordinary C compiled with `gcc -m32 -ffreestanding` (calling
`CreateWindowExA`, `BeginPaint`, `FillRect`, `TextOutA`, ... from
`win32_proto.h`) and linked as ELF; `tools/elf2pe.py` then turns the ELF into a
PE32 with a real import table, so the same source could target real Windows if
compiled with a Windows compiler.

### Test rig (no QEMU needed)

`tools/test_harness.c` is a freestanding re-host of the kernel UI that runs
under [Unicorn](https://www.unicorn-engine.org/):

```sh
python3 -m pip install unicorn pillow     # once
sh tools/build_test.sh
/tmp/venv/bin/python tools/run_unicorn.py # boots the kernel UI, runs notepad.exe,
                                          # dumps build/test/screen.ppm
APP=mines.exe CLICKS="322,210,1" /tmp/venv/bin/python tools/run_unicorn.py
```

`APP` picks the exe to launch, `CLICKS` is a `;`-separated list of `x,y,button`
clicks injected into the mouse driver (button `1` = left, `2` = right), and
`build/test/screen.ppm` is the resulting framebuffer (convert with Pillow to
PNG).

`tools/run_kernel.py` is the next level up: instead of the re-hosted harness it
loads the **real** `build/kernel.bin` at 1 MB with the bootinfo block stage 2
builds, fakes the COM1/LFB/PIT, and drives the kernel's own main loop:

```sh
ICON=winmine STOP_LOOP=80 /tmp/venv/bin/python tools/run_kernel.py   # real kernel, 1024x768
LAUNCH_SEQ=winmine,winmine STOP_LOOP=60 /tmp/venv/bin/python tools/run_kernel.py
/tmp/venv/bin/python tools/check_board.py build/kernel_screen.ppm
```

It exists because the harness hides real bugs (it has no interrupts, no window
manager and a different memory map).  Two such bugs were fixed after the OS
first booted on a real VM: `_acmdln` was exported as a function although msvcrt
declares it as a `char *` **variable** (the app dereferenced our opcode bytes
as a string pointer), and an app's GDI memory DCs/bitmaps were never released,
so launching winmine a second time found the 16-slot DC pool exhausted - the
header painted (`SetDIBitsToDevice` draws straight to the screen) but the
`BitBlt`-based playfield came out empty.

`make test` runs the whole regression headlessly (notepad, mines and the real
winmine through the harness, then the real kernel binary with winmine launched
twice, asserting the playfield is actually painted); it expects
the test interpreter at `/tmp/venv/bin/python` unless you pass
`TESTPY=/path/to/python`.

## API coverage

`tools/winapi_spec.py` is the single source of truth for the API surface; the
generated `kernel/winapi_exports.c` and `apps/include/win32_proto.h` are kept in
sync by `python3 tools/gen.py`, which the Makefile runs automatically when the
spec changes. Highlights:

* **kernel32**: `CreateFileA/ReadFile/WriteFile/GetFileSize/CloseHandle`,
  `GlobalAlloc/GlobalFree/LocalAlloc/HeapAlloc/VirtualAlloc`,
  `ExitProcess/GetTickCount/Sleep/GetLastError/SetLastError`,
  `lstrlenA/lstrcpyA/lstrcmpA/lstrcmpiA`, `LoadLibraryA/GetProcAddress`,
  `GetCommandLineA`, `GetSystemTimeAsFileTime`, ...
* **user32**: `RegisterClassA/RegisterClassExA/CreateWindowExA/DestroyWindow`,
  `ShowWindow/UpdateWindow/MoveWindow/SetWindowTextA/GetWindowTextA`,
  `GetMessageA/PeekMessageA/TranslateMessage/DispatchMessageA/SendMessageA/PostMessageA`,
  `DefWindowProcA/PostQuitMessage/SetFocus/GetFocus/SetTimer/KillTimer`,
  `MessageBoxA`, `GetClientRect/GetWindowRect`, `SetWindowLongA/GetWindowLongA`,
  `InvalidateRect`, `SetCursorPos`, ...
* **gdi32**: `BeginPaint/EndPaint/GetDC/ReleaseDC`,
  `FillRect/Rectangle/Ellipse/MoveToEx/LineTo/BitBlt/PatBlt`,
  `TextOutA/DrawTextA/GetTextExtentPoint32A`,
  `CreateSolidBrush/CreatePen/CreateBitmap/SelectObject/DeleteObject/DeleteDC`,
  `SetTextColor/SetBkColor/SetBkMode`, ...

## Limitations / notes

* The Win32 layer is an API-compatible subset, not binary-compatible with
  every real Windows program: apps must be linked against `win32_proto.h`
  (there is no `kernel32.dll` on disk — imports are resolved by name to kernel
  functions at load time).
* The FAT12 filesystem is read-only (Save in Notepad reports that the ramdisk
  is read-only).
* One app runs at a time (the desktop launches a new app after closing the
  current windows).
* The interpreter is single-threaded and slice-based; there is no paging, no
  user/kernel separation, and no preemptive multitasking for apps.
