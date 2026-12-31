# OS-windows-replaced — architecture notes

This document describes the moving parts in more detail than the README.

## Boot chain

```
BIOS
 └─ LBA 0  boot1.S  (512 B @ 0x7C00)  INT 13h CHS read of LBA 1..8
     └─ LBA 1..8  boot2.S  (4 KB @ 0x8000)
         ├─ INT 15h E820  → bootinfo+32, count at bootinfo+28 (max 32 entries)
         ├─ INT 10h VBE   → best mode from [0x115, 0x114, 0x112, 0x118, 0x101]
         ├─ LBA 9 header  → {u32 'KRNL', u32 sectors}
         ├─ LBA 10..      → kernel copied to 0x100000 via a 64 KB bounce at 0x10000
         ├─ LBA 10+N..2879 → FAT12 region copied to 0x800000 (ramdisk)
         └─ protected mode (flat GDT) → jmp 0x100000 (EBX = bootinfo @ 0x8000)
```

`tools/mkimage.py` assembles the 1.44 MB floppy: boot sector, stage 2, kernel
header, padded kernel, then the FAT12 region; the remainder is zero filled.
`tools/mkiso.py` wraps the same floppy as an El Torito floppy-emulation image
(boot catalog at LBA 19, boot image at LBA 21).

## Kernel subsystems

| File | Responsibility |
|---|---|
| `entry.S` | clears BSS, sets up a 64 KB kernel stack, calls `kmain(bootinfo)` |
| `idt.c` / `isr.S` | IDT, PIC remap, PIT timer tick, IRQ dispatch, exception panic |
| `kbd.c` | PS/2 keyboard scancode → ASCII (set 1) |
| `net.c` | PS/2 mouse (IRQ12), exports `mouse_x/mouse_y/mouse_buttons` |
| `video.c` | 32-bit linear framebuffer, font8x8 console, scroll, pixel ops |
| `thread.c` / `switch.S` | cooperative threads (used by modal dialogs/sleep) |
| `fs.c` | FAT12 volume parsed from the ramdisk: find files, follow cluster chains |
| `msg.c` | per-thread message queues, `WM_QUIT` handling |
| `gui.c` | window pool, decorations, controls, painting, input pump, taskbar, Start menu, desktop icons |
| `win32.c` | the Win32-style API implementations (user32/gdi32/kernel32) |
| `interp.c` / `interp_ops.h` | PE32 loader, x86-32 interpreter, API dispatch, nested callback entry |
| `winapi_exports.c` | generated `{dll, name, fn}` table + per-export argument counts |

### Window model (`kernel/gui.h`)

```c
typedef struct window {
    int used, visible, enabled, focused, is_desktop;
    u32 hwnd, parent, proc, exstyle, style;
    char cls[16], title[64];
    int x, y, w, h;        /* outer frame */
    int cx, cy;            /* client size */
    u32 child, sibling;    /* child list per window */
    char *text; int text_cap, text_len, caret, hscroll, vscroll;
    u32 id;
} window_t;
```

Coordinates: `win_client_x/y()` give the screen position of a window's client
area (frame + title bar). Child control coordinates are relative to their
parent's client area. `gui_send_message()` dispatches through
`pe_call_proc()` so the app's window procedure runs inside the interpreter.

Drawing from an app is done through the global DC (`gdi_state_t`): the DC
carries colours, clip rectangle, pen position and **origin**. `BeginPaint` /
`GetDC` set the origin to the window's client origin, so `FillRect`,
`TextOutA`, `MoveToEx`/`LineTo`, etc. use plain client coordinates.

### PE loading and the interpreter

`pe_load()`:

1. `fs_open()` the `.exe` from the ramdisk.
2. Copy headers + each section (fixing the section-table address arithmetic).
3. Walk the import directory: for each `IMAGE_IMPORT_DESCRIPTOR` and each
   lookup entry, find the function by name in `winapi_exports[]` (by name,
   ignoring the DLL) and write the kernel function address into the IAT slot.
4. The image lives **physically at `0x02000000`** (its preferred base), because
   the kernel is flat and this makes every app virtual address real — the API
   layer can then dereference app strings/structs without translation.

`vm_run()` executes 200k instructions per slice:

```
loop:
  if eip is an exported win32_* address:
      na    = winapi_nargs_export(idx)
      args  = [esp+4], [esp+8], ...           (stdcall: [esp] is the return address)
      if function is GetMessageA and the queue is empty: blocked=1; break
      if function is Sleep and the wake tick is in the future: blocked=1; break
      ret   = call_api(idx, args, na)          (called via an exact-arity stdcall typedef)
      esp   = esp + 4 + 4*na
      eax   = ret
      eip   = *(u32*)old_esp
  else:
      if eip == 0 || eip == -1: stop
      step_instruction()
```

`vm_call_nested()` does the same for a window procedure: it pushes a sentinel
return address plus `hwnd, msg, wparam, lparam` on the app stack, runs until
EIP reaches the sentinel, then restores the outer register state.

### Interpreter coverage

`interp_ops.h` implements the integer subset GCC emits for freestanding C:

* prefixes: `66` (operand size), segment overrides, `F0` lock
* ALU: `00..3D`, `80/81/82/83` (imm forms), `84/85` (test), `86/87` (xchg),
  `A8/A9` (test al/eax, imm), shifts `C0/C1/D0/D1/D2/D3`, `F6/F7` group 3
  (not/neg/mul/imul/div/idiv), `FE/FF` groups 4/5 (inc/dec/call/jmp/push)
* moves: `88..8C`, `8F`, `A0..A3`, `B0..BF` (mov r8/r32 imm), `C6/C7`
* `8D` (lea), `8E/8F`, `0F B6/B7` (movzx), `0F BE/BF` (movsx), `0F AF` (imul),
  `0F 80..8F` (near jcc), `0F 90..9F` (setcc), `0F A3` (bt), `0F A4/A5`
  (shld/shrd), `0F B0/B1` (cmpxchg), `0F C8..CF` (bswap), `0F 31` (rdtsc),
  `0F A2` (cpuid)
* control: `70..7F` (short jcc), `E8` (call rel32), `E9/EB` (jmp), `C3/C2`
  (ret), `FF /2 /4` (call/jmp indirect — this is how `jmp *__imp_X` thunks work)
* stack: `50..5F`, `60/61` (pusha/popa), `68/6A` (push imm), `9C/9D`
* string ops `A4..A7`, `AA..AF` with `DF/FC/FD` (`rep movsb/stosb` — used by
  `memcpy`/`memset`), `99` (cdq), `98` (cwde), `F8..FD` flag ops, `90` (nop)

Condition codes honour the inversion bit (`cond()`), e.g. `74` = JE, `75` = JNE,
`72` = JB, `73` = JAE, `7C` = JL, `7D` = JGE.

### App toolchain

```
apps/notepad.c ──gcc -m32 -ffreestanding──► notepad.o
apps/crt0.S (calls main, then ExitProcess)
apps/runtime.c (memcpy/memset/strlen/... + 64-bit helpers)
apps/gen_thunks.S   (call X → jmp *__imp_X)
apps/gen_iat.S      (.idata: one .long 0 per imported symbol, declaration order)
apps/app.ld         (.text @ 0x02001000, .idata page-aligned)
        │
        ▼  ld -m elf_i386 -T apps/app.ld -nostdlib --emit-relocs
    notepad.elf
        │  tools/elf2pe.py --subsystem WINDOWS
        ▼
    notepad.exe  (PE32: .text .rdata .data .idata .idata2 .reloc,
                  import directory for KERNEL32.DLL/USER32.DLL/GDI32.DLL)
```

`elf2pe.py` keeps the ELF virtual addresses as RVAs and asserts that the
`__imp_*` slots appear in `IMPORT_LIST` order — an earlier bug had GNU ld emit
the slots in reverse order, so every IAT slot pointed at the wrong API and
calls jumped into the middle of unrelated functions.  It also requires the API
list to be **contiguous per DLL** (the PE import directory has one IAT run per
DLL); `tools/gen.py` now groups `APIS` by DLL for exactly that reason, since
appending new APIs to the list used to interleave DLLs and silently corrupt
every remaining import.

### Running third-party PE32 binaries

The interpreter is not limited to the bundled apps.  `google_drive/winmine.exe`
— the genuine Windows XP Minesweeper, a 119 KB Unicode PE32 linked at
`0x01000000` with a 102-slot import table and an `.rsrc` tree — runs unchanged:

* `pe_load()` honours the image's preferred base, so no relocation is needed,
  fills the IAT by name against the exported API table, and maps the resource
  tree (`FindResourceW`/`LoadResource`/`LockResource` hand back pointers into
  the loaded image, tagged `0x70000000 | rva`).
* The 4-bit DIB sprite sheets (tiles, LED digits, smiley) are pushed to the
  framebuffer by `SetDIBitsToDevice` and then blitted with `BitBlt`; the
  bottom-up scanline index is `idx = top_down ? startScan + j
  : startScan + (lines - 1 - j)` because XP passes `lpBits` already offset
  into a tall sheet.
* `wParam`-style INI settings go through the registry/profile shim
  (`GetPrivateProfileIntW`, `RegQueryValueEx*`); `reg_seed_defaults()` seeds
  the defaults XP expects, including `Color`, which selects the colour sprite
  set (410/420/430) over the monochrome one (411/421/431).
* The GUI input pump delivers `WM_LBUTTONDOWN`/`WM_LBUTTONUP` **and**
  `WM_RBUTTONDOWN`/`WM_RBUTTONUP` to top-level windows; Minesweeper needs the
  button-up message to complete a press, and the right button for flags.

### Test harness

`tools/test_harness.c` compiles the same `fs.c`, `gui.c`, `msg.c`, `win32.c`,
`interp.c` and `winapi_exports.c` into a freestanding ELF loaded at 0x10000 by
Unicorn (`tools/run_unicorn.py`):

* bootinfo is synthesised at 0x8000 (640x480x32, LFB at 0x01000000), ramdisk at
  0x800000 (FAT12 region sliced out of `build/os.img` at `10 + kernel_sectors`),
  stack at 0x5F0000 (above the kernel `.bss`).
* 24 slices are run; after slice 4 the scripted clicks from `CLICKS` are
  injected by writing `mouse_x/mouse_y/mouse_buttons` and calling
  `gui_input_pump()`, each followed by a few more slices so the app can react.
  The third field is the button mask (`1` = left, `2` = right).
* `get_tick_count()` advances 10 ms per slice and `gui_check_timers()` is
  called each slice, so `SetTimer`/`WM_TIMER` work in the harness (winmine's
  clock LED counts).
* the 640x480 framebuffer is dumped to `build/test/framebuffer.bin` and
  `build/test/screen.ppm`.
* `gui_headless = 1` makes `gui_message_box()` draw once and return the default
  button instead of blocking forever waiting for input.

Example: `APP=mines.exe CLICKS="322,210,1" /tmp/venv/bin/python tools/run_unicorn.py`
runs Minesweeper and left-clicks the first cell, producing
`docs/screenshots/minesweeper-playing.png`.

The real Windows binary is exercised the same way:
`APP=winmine.exe CLICKS="104,165,1" /tmp/venv/bin/python tools/run_unicorn.py`
boots the OS, loads `winmine.exe`, clicks a cell and reveals the board
(`docs/screenshots/winmine.png`); adding `;232,181,2` right-clicks a covered
cell and plants a flag.  `tools/run_unicorn.py` slices the FAT12 region out of
`build/os.img` using the kernel sector count stored at LBA 9, so it always
matches the image the Makefile produced.

## Known bugs fixed during bring-up (for reference)

| Symptom | Root cause |
|---|---|
| `fs opened` 0 files / garbage FAT | `fat_next()` read the FAT from offset 0 instead of `fat_lba * bps` |
| PE had no `.text` | section header pointer was `data + secs + i*40` with `secs` already absolute |
| `unhandled opcode 80/81/83` | missing ALU-immediate cases in the interpreter |
| EIP 0 after `BeginPaint` | `call_api` invoked the API through a 12-arg stdcall typedef, unbalancing the host stack, and then `args[i]` read the return address as arg0 |
| Calls to arbitrary addresses | IAT slots emitted in reverse order (tentative/COMMON ordering) → now `apps/gen_iat.S` + an assertion in `elf2pe.py` |
| `CreateFileA("")` | app pointers were virtual (0x02000000) but the image was on the heap → image now loaded physically at its preferred base |
| `CreateWindowExA` returned 0 | arity > 8 wasn't supported by the dispatcher |
| Infinite loop on JNE | `cond()` ignored the condition-code inversion bit |
| App crashed when wndproc was called | GUI called app code natively → `pe_call_proc()` nested interpreter entry |
| Controls painted at (0,0) | GDI DC had no client origin → `gdi_state_t.org_x/org_y` |
| mines.exe called random APIs with shifted arguments | `APIS` was no longer grouped by DLL, so `elf2pe.py`'s per-DLL IAT arrays overwrote each other → `gen.py` groups by DLL |
| winmine revealed no cell on click | `gui_input_pump()` only sent `WM_LBUTTONUP` to child controls, never to top-level windows → button-up is now delivered to the window under the cursor |
| winmine sprite tiles garbled | `SetDIBitsToDevice` indexed scanlines from the sheet height instead of `StartScan`/`cLines` |
| winmine tiles monochrome | `GetPrivateProfileIntW("Color")` missed because defaults were never seeded → `reg_seed_defaults()` in `pe_load()` |
| Window closed but app never exited | `GetMessageA(0,0,0)` didn't match `WM_QUIT` → `msg_peek` treats `min==0&&max==0` as "all messages" |
