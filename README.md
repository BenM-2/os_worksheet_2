# OS Worksheet 2

A small 32-bit x86 hobby kernel, built by following [The little book about OS development](https://littleosbook.github.io/). It boots with GRUB (legacy), runs in a higher-half virtual address space, handles keyboard interrupts, and presents a tiny text shell. Process creation and ring 3 entry are written but not wired into `kernel_main` yet.

High-level view of how the system fits together:

```mermaid
flowchart TD
    BIOS --> GRUB["GRUB bootloader"]
    GRUB --> Loader["loader.asm"]

    subgraph kernel ["Kernel"]
        Loader --> Kmain["kmain.c"]
        Kmain --> DrvDir
        Kmain --> IntDir
        Kmain --> MemDir
        Kmain --> TuiDir

        subgraph DrvDir ["drivers/"]
            gdt["gdt.c<br/>GDT + TSS"]
            keyboard["keyboard.c"]
            framebuffer["framebuffer.c<br/>Frame Buffer API"]
            io["io.asm<br/>port I/O"]
        end

        subgraph IntDir ["interrupts/"]
            interrupts["interrupts.c<br/>IDT + dispatch"]
            pic["pic.c"]
        end

        subgraph MemDir ["memory_allocation/"]
            pfa["page_frame_allocation.c<br/>frames, paging, k_malloc"]
            paging["paging.asm"]
            process["process.h +<br/>enter_user_mode.asm"]
        end

        subgraph TuiDir ["tui/"]
            tui["tui.c<br/>shell"]
            tui_apps["tui_apps.c<br/>commands"]
            tui_keyboard["tui_keyboard.c"]
        end

        subgraph SysDir ["syscalls/ (not wired in yet)"]
            syscalls["syscalls.c<br/>empty"]
        end

        interrupts --> pic
        interrupts -->|"keyboard callback"| tui_keyboard
        tui_keyboard --> keyboard
        tui_keyboard --> tui
        tui --> tui_apps
        tui --> framebuffer
        tui_apps --> framebuffer
        pfa --> paging
    end

    subgraph UserSpace ["user space (not wired in yet)"]
        program["modules/program.asm<br/>GRUB module"]
    end

    process -.->|"iret to ring 3"| program
    program -.->|"int 0x80"| syscalls
    syscalls -.-> interrupts
```

## Contents

1. [Quick start](#quick-start)
2. [Progress](#progress)
3. [Repository layout](#repository-layout)
4. [Boot sequence](#boot-sequence)
5. [Design decisions](#design-decisions)
   - [Project-wide conventions](#project-wide-conventions)
   - [Boot and memory layout](#boot-and-memory-layout)
   - [Segmentation (GDT / TSS)](#segmentation-gdt--tss)
   - [Interrupts and PIC](#interrupts-and-pic)
   - [Physical memory manager](#physical-memory-manager)
   - [Paging and the kernel heap](#paging-and-the-kernel-heap)
   - [Processes and user mode](#processes-and-user-mode)
   - [Framebuffer driver](#framebuffer-driver)
   - [Keyboard](#keyboard)
   - [Text UI (shell)](#text-ui-shell)
   - [Build system](#build-system)
6. [Framebuffer API reference](#framebuffer-api-reference)
7. [Interrupt handlers](#interrupt-handlers)
8. [TUI commands](#tui-commands)
9. [Self-tests](#self-tests)
10. [Known limitations](#known-limitations)

---

## Quick start

### Prerequisites

| Tool | Purpose |
|------|---------|
| Make | Build system |
| GCC (with 32-bit support, `-m32`) | C compilation |
| NASM | Assembly |
| GNU `ld` (binutils) | Linking (`-melf_i386`) |
| `genisoimage` | Builds the bootable ISO |
| QEMU (`qemu-system-i386`) | Emulation |
| `telnet` | Talking to the QEMU monitor (`make telnet`, `close.sh`) |

### Running

| Command | What it does |
|---------|--------------|
| `make qemu_run` | Runs the OS in a QEMU window and writes a CPU log (`-d cpu`) |
| `make qemu_run_quiet` | Runs with `-nographic` |
| `make clean && make qemu_run_curses` | Runs in the terminal using curses, with the QEMU monitor on `telnet localhost 45454` |
| `make telnet` | Connects to that monitor (use a second terminal or a tmux pane) |
| `make EXPERIMENTAL=1 qemu_run_curses` | As above, but uses the software cursor (see [Framebuffer driver](#framebuffer-driver)) |
| `./close.sh` | Sends `q` to the monitor over telnet to quit QEMU |

The curses target also routes the serial port to your terminal (`-serial chardev:char0`), which is where `panic()` messages appear.

`make clean` removes `build/`, `iso/boot/kernel.elf` and `os.iso`.

> **Task 1 note:** the original exercise loaded `0xCAFEBABE` into `eax`. The current loader no longer does this: it sets `eax` to the Multiboot magic (`0x1BADB002`) and passes the Multiboot info pointer to `kernel_main` as a C argument.

---

## Progress

I have completed everything until `chapter 12`/`page 72` in [The little book about OS development](https://littleosbook.github.io/).

Implemented so far (see the sections below): higher-half kernel, physical page allocator, page directories/tables, temporary kernel mappings, a bump-style kernel heap, TSS, user-mode segments, and a process loader with an `iret` into ring 3. The user-mode path is currently commented out in `kmain.c`.

---

## Repository layout

```
include/            Headers, grouped by subsystem. Every subdirectory is on the
                    include path, so headers are included by bare name
                    (#include "framebuffer.h").
  drivers/          framebuffer, gdt, io, keyboard, multiboot
  interrupts/       interrupts, interrupt_callbacks, pic, hardware_interrupt_enabler
  memory_allocation/ page_frame_allocation, paging, process
  syscalls/         syscalls (also holds the TSS definition)
  tui/              tui, tui_apps, tui_keyboard
  utils/            ascii, err, k_args, kbool, kmem, kstring, type
source/             Implementations, mirroring include/
  loader.asm        Multiboot header, boot paging, jump to higher half
  link.ld           Linker script
  kmain.c           kernel_main and in-kernel self-tests
iso/                Files copied into the ISO (GRUB menu.lst, stage2_eltorito, module)
modules/program.asm Sample user program (flat binary, loaded as a GRUB module)
makefile
close.sh            Quits QEMU through the monitor
```

`source/file_handling/file_system.c` is a fully commented-out sketch of a VFS, and `source/syscalls/syscalls.c` is empty. Both are placeholders.

---

## Boot sequence

1. GRUB loads `kernel.elf` at 1 MiB physical and the module `/modules/program`, then jumps to `loader` with paging off and `ebx` pointing at the Multiboot info structure.
2. `loader` fills one page table that maps the first 4 MiB, installs it at both PDE 0 and PDE 768, turns paging on, and jumps into the higher half.
3. In the higher half it removes the identity mapping (PDE 0), sets up the kernel stack, and calls `kernel_main(ebx + 0xC0000000)`.
4. `kernel_main` then runs, in this order:
   1. disable interrupts
   2. `gdt_init()` and `tss_set_kernel_stack(kernel_stack_top)`
   3. `page_init()` using the linker symbols and the Multiboot memory map
   4. `interrupts_install_idt()`
   5. enable interrupts
   6. run the self-tests ([Self-tests](#self-tests))
   7. `tui_start()`

---

## Design decisions

### Project-wide conventions

| Decision | Detail |
|----------|--------|
| **Freestanding C, no libc** | Required by the course's limitations, so everything normally provided by libc that the kernel needs is written in `include/utils/`. |
| **Header-only utilities** | Kept as `static inline` functions in headers so they are portable: they can be included anywhere with no separate source file to build or link. |
| **Own fundamental types** | Makes it easy to unify types and conventions across the whole kernel. |
| **Warnings are errors** | Built with `-Wall -Wextra -Werror` to keep the code good quality and robust. |
| **Inline assembly lives in `.asm` files** | No inline assembly in C, only C wrappers around NASM functions. This keeps things consistent, since all assembly is compiled separately by NASM. |
| **Named flags instead of magic numbers** | For visibility and human-readable expressions. |
| **Return conventions** | Each kind of function has a consistent way of reporting failure, so callers always know what to check. Shell commands return `ERR_t`; memory functions return `0`/`NULL` on failure; `map_page` and its helpers return `0` on success and `1` on failure. The `0` sentinel is safe for the allocator because frame 0 is never handed out. |
| **`panic()`** | Writes to the serial port (`0x3F8`) and halts. The serial port has no dependency on the framebuffer or TUI, so `panic()` still works in early boot, for example when `page_init` finds no memory map. |
| **Documentation style** | Doxygen comments (`@file`, `@brief`, `@param`, `@retval`, `@note`, `@warning`, `@see`) give one consistent format that tools can render. They also record contracts that aren't visible in the code, such as which kmap slots a function uses and which calls are not reentrant. |
| **Callback tables to decouple layers** | Callbacks let different behaviour be assigned without having to edit the file that calls them. The interrupt layer only knows `Interrupt_callbacks`, and the TUI keyboard layer only knows `TUI_keyboard_Callbacks`; higher layers register their own handlers at start-up. |

### Boot and memory layout

| Decision | Why / detail |
|----------|--------------|
| **Higher-half kernel at `0xC0000000`** | `link.ld` places `.boot` at 1 MiB physical (VMA = LMA), then sets the VMA of everything else to `physical + 0xC0000000` using `AT(...)`. The lower 3 GiB is left free for user space. |
| **Multiboot 1 header with flags `0x3`** | Only bits 0 and 1 are set; see [Multiboot header flags](#multiboot-header-flags) below. |
| **Boot paging is one page table** | A single 4 KiB table maps phys `0–4 MiB` at both `0x0` and `0xC0000000`. The identity entry is only needed until the jump to the higher half and is cleared immediately after (`invlpg [0]`). |
| **Consequence: early boot data must be in the first 4 MiB** | The kernel image, the Multiboot info and the memory map are read through the higher-half window before the allocator exists, so they must lie below 4 MiB. |
| **`boot_page_directory` / `boot_page_table` are exported** | They live in `.bss` (page aligned, 4 KiB each) and are `global`, so C code can edit them (kmap slots) and copy kernel PDEs from them. |
| **Single 4 KiB kernel stack** | Reserved in `.bss` right after the boot tables. `kernel_stack_top` is also exported for the TSS. |
| **Linker symbols carry the kernel's extent** | `kernel_{virtual,physical}_{start,end}` are defined in `link.ld`, and `kmain.c` takes their *addresses* and passes them to `page_init` in a `start_vars` struct. Sections are page-aligned. |
| **`ebx` is adjusted before the call** | The loader adds `KERNEL_VBASE` to the Multiboot pointer so C code can dereference it directly. |
| **Framebuffer address** | VGA text memory is accessed at `0xC00B8000` (physical `0xB8000` seen through the higher-half mapping). |

#### Multiboot header flags

The header lives in the `.boot` section (placed first in the image at 1 MiB) and holds three 32-bit words: the magic `0x1BADB002`, the flags, and a checksum chosen so that `magic + flags + checksum = 0`. In `loader.asm` the flags value is the constant `ALIGN_MODULES` (`0x00000003`), which sets two flags at once.

| Bit | Flag | Set? | Effect and why it matters here |
|-----|------|------|--------------------------------|
| 0 | Page-align modules | Yes | GRUB loads every module on a 4 KiB boundary. `process_load_binary` copies a module one frame at a time through the kmap slots (`mod_start + offset`), which relies on that alignment. |
| 1 | Memory information | Yes | GRUB fills in the memory fields of the Multiboot info struct, including the memory map (`mmap_addr` / `mmap_length`). `page_init` needs the map to know which frames are usable, and `panic()`s if `MULTIBOOT_INFO_MEM_MAP` is missing. |
| 2 | Video mode info | No | GRUB leaves the display in VGA text mode, which the framebuffer driver expects (`0xB8000`). |

### Segmentation (GDT / TSS)

| Index | Selector | Descriptor |
|-------|----------|------------|
| 0 | `0x00` | Null |
| 1 | `0x08` | Kernel code, DPL 0 |
| 2 | `0x10` | Kernel data, DPL 0 |
| 3 | `0x18` | User code, DPL 3 (used as `0x1B`) |
| 4 | `0x20` | User data, DPL 3 (used as `0x23`) |
| 5 | `0x28` | TSS |

- **Flat model.** All code/data segments cover base `0`, limit `0xFFFFFFFF`, 4 KiB granularity, 32-bit. Protection is done with paging, not segmentation.
- **User selectors are OR'd with RPL 3** in `enter_user_mode.asm`.
- **`lgdt_pub` reloads every segment register** and does a far jump to `0x08` to flush CS.
- **The TSS is used only for its stack fields.** `ss0`/`esp0` tell the CPU which stack to switch to on a ring 3 → ring 0 transition. No hardware task switching is used. `tss_set_kernel_stack()` is called once with the single kernel stack; a per-process kernel stack is a future change.
- **The TSS descriptor** is a system descriptor (S bit clear, type `0x9` = 32-bit available TSS), loaded with `ltr`.

### Interrupts and PIC

| Decision | Detail |
|----------|--------|
| **All 256 IDT entries are allocated; only two are populated** | Vector 33 (keyboard) and vector `0x80` (system call). Unpopulated entries are not present. |
| **32-bit interrupt gates** | Type `0x0E` (so `IF` is cleared on entry), selector `0x08`. The DPL is a parameter: `0` for hardware, `3` for the syscall gate so user code may execute `int 0x80`. |
| **One assembly stub per vector, one shared C handler** | Stubs come from NASM macros that push the vector number and jump to `common_interrupt_handler`. |
| **Uniform stack layout** | Vectors without a CPU error code push a dummy `0` so `struct stack_state` is the same for all. A second macro exists for vectors that do push an error code (none registered yet). |
| **Registers saved by hand** | `common_interrupt_handler` pushes `eax, ebx, ecx, edx, ebp, esi, edi` (not `pusha`) in the order of `struct cpu_state`, so `interrupt_handler(cpu_state, interrupt, stack_state)` receives them as ordinary cdecl arguments. |
| **PIC remapped to `0x20`/`0x28`** | Moves hardware IRQs out of the CPU exception range, so IRQ1 arrives as vector 33. `io_wait()` uses the delay from writing a byte to I/O port `0x80` to give the PIC a reasonable wait time between initialisation words. |
| **Everything masked, then only IRQ1 unmasked** | New devices are opt-in. |
| **End of interrupt (EOI) is the callback's job** | The dispatcher does not acknowledge the PIC; `tui_keyboard_callback` calls `pic_acknowledge()`. `pic_acknowledge` ignores vectors outside the PIC range and sends the end of interrupt (EOI) to the slave as well when needed. |
| **System call vector is wired but empty** | The gate and assembly stub for `0x80` are installed, but `interrupt_handler()` has no case for it, so it is currently ignored by the `default:` branch. This is because there are currently no syscalls implemented. |
| **Interrupts are off during setup** | `kernel_main` disables them first and enables them only after the IDT is loaded. This keeps setup reproducible: no stray interrupt can alter it and cause an error on a given launch. |

### Physical memory manager

Implemented in `source/memory_allocation/page_frame_allocation.c`.

| Decision | Detail |
|----------|--------|
| **Flat bitmap, one bit per 4 KiB frame** | `static page_type pages[BITMAP_BYTES]` with `page_type = u8int`. `1 = used`, `0 = free`. This replaced an earlier tiered idea (`MAX_NODES`, 8/32/128/512 KiB block sizes), whose macros are still in the header. |
| **Covers the first 3 GiB** | `MAX_PAGES = 0xC0000000 / 4 KiB`, so the bitmap is 96 KiB in `.bss`. |
| **Default-deny initialisation** | `page_init` marks every frame used, releases what the Multiboot memory map reports as `AVAILABLE`, then re-reserves what must not be handed out. |
| **Reserved regions** | Everything from physical 0 to the end of the kernel (this also protects the BIOS area, the first MiB and the boot page tables), the Multiboot info struct, the memory map, the module list and each module's contents, and the two kmap slot frames (`0x3FE000–0x400000`). |
| **Rounding is conservative** | `release_region`/`reserve_region` round the start down and the end up, so partially covered frames are treated as part of the region. |
| **Regions are clamped to 4 GiB** | Entries above 4 GiB are ignored; ones straddling it are truncated. |
| **First-fit, lowest address first** | `page_alloc()` scans from frame 1 and returns the physical address, or `0` when out of memory. |
| **`page_free` trusts the caller** | No alignment or double-free checks. |
| **Missing memory map is fatal** | `panic()` if GRUB did not provide `MULTIBOOT_INFO_MEM_MAP`. |
| **Contiguous allocation helper** | `alloc_size()` finds a contiguous run of frames, because `k_malloc` maps physical and virtual ranges one-to-one. |

### Paging and the kernel heap

| Decision | Detail |
|----------|--------|
| **Two temporary mapping slots ("kmap")** | Physical memory above the first 4 MiB is not permanently mapped, so to touch an arbitrary frame the kernel maps it into one of two fixed virtual windows: `0xC03FE000` (slot 0) and `0xC03FF000` (slot 1). They are the last two entries of `boot_page_table`, and the matching physical frames are reserved. `kmap()` writes the PTE and runs `invlpg`. |
| **kmap is deliberately minimal and not reentrant** | Each function documents which slots it uses (`pd_create`: slot 0; `map_page`: slot 0 for the directory and slot 1 for the table; `process_load_binary`: both). Mapping a new frame invalidates the previous pointer for that slot. |
| **Because slots live in the boot page table** | They are visible in every address space created by `pd_create()`. |
| **Every address space shares the kernel** | `pd_create()` allocates and zeroes a directory, then copies PDEs 768–1022 from `boot_page_directory`. User entries (0–767) start empty. |
| **PDE 1023 is a self-reference** | Set up for a possible recursive-mapping scheme. `map_page` currently uses kmap instead, so nothing depends on it yet. |
| **`map_page(pd, virt, phys, flags)`** | Splits `virt` into a 10-bit directory index and a 10-bit table index; allocates and zeroes a page table if needed; writes `(phys & 0xFFFFF000) \| (flags & 0xFFF) \| PTE_PRESENT`. Existing mappings are overwritten without a warning. |
| **Permissions are decided at PTE level** | A new PDE is always `PRESENT \| RW`, with only the *user* bit copied from the flags, so the PTE has the final say. |
| **TLB flush only when it matters** | `invlpg` runs only if the directory being edited is the one currently in CR3. |
| **`map_range` rolls back on failure** | If a page table cannot be allocated part-way, the pages mapped so far are unmapped. `unmap_page` returns the frame it held. |
| **Do not map into `0xC0000000–0xC03FFFFF`** | That range belongs to the shared boot page table. |
| **Kernel heap (`k_malloc`)** | A page-granular bump allocator starting at virtual `0xC0400000` — the first address past the boot table's coverage. Each allocation gets whole pages, with a `mem_block_t` header in front (`size`, `next`, `prev`, `free`, `magic = 0xB10CB10C`). The magic catches corruption and bad frees; the list pointers and `free` flag are reserved for a future free list. There is no `k_free` yet. |
| **Heap uses the current page directory** | `pd_get()` caches CR3 on first use (or creates a directory if CR3 is empty). |

### Processes and user mode

| Decision | Detail |
|----------|--------|
| **Programs are flat binaries delivered as GRUB modules** | `iso/modules/program` is a raw binary (assembled from `modules/program.asm` with `nasm -f bin`), loaded by GRUB per `iso/boot/grub/menu.lst`. |
| **Module memory is protected** | `page_init` reserves the module list and every module's frames, so the allocator cannot overwrite them. |
| **Fixed user layout** | Code at `0x00000000` upward (`USER_CODE_VA`), a one-page stack at `0xBFFFF000` (`USER_STACK_VA`) with the initial `esp` at `0xBFFFFFFB` (`USER_STACK_TOP`). Everything below `0xC0000000` is user-accessible. |
| **Creation is split into small steps** | `process_alloc_frame` (frames for code + 1 stack), `process_load_binary` (copy through kmap, zero the tail of the last frame and the whole stack), `process_map` (new page directory, map code and stack with `PTE_RW \| PTE_USER`), then `process_create` ties them together and sets `entry` and `user_esp`. Failures free what was allocated. |
| **Entering ring 3** | `asm_enter_user_mode(pd, entry, esp)` disables interrupts, loads CR3, loads the user data selector into `ds/es/fs/gs`, builds an `iret` frame (`ss`, `esp`, `eflags = 0x202`, `cs`, `eip`) and executes `iret`. `eflags` has the always-one bit and `IF` set, so interrupts come back on in user mode. |
| **Current status** | `process_create`/`process_enter` are commented out in `kernel_main`. |

### Framebuffer driver

| Decision | Detail |
|----------|--------|
| **Packed two-byte cell** | `FrameBuffer { asci_char; FG_BG }` is `__attribute__((packed))` and overlays VGA text memory directly. Foreground is the low nibble, background the high nibble. |
| **`FB_COLOUR` mirrors the 16 VGA colours** | Hence the colour limit in the `bg`/`fg` commands. |
| **Read-modify-write on cells** | Colour setters copy the cell, mask out only their nibble, then write it back, so a colour change never disturbs the character or the other colour. |
| **Mechanism, not policy** | The API provides primitives only. Higher-level behaviour such as clearing the screen belongs in whichever program uses it (`clear` is a TUI command, not a framebuffer function). |
| **Public API + one internal helper** | Everything in the endpoint table is public. `FB_ROW_COL_TO_INDEX` is `static` and wraps both axes with modulo, so out-of-range rows/columns wrap instead of corrupting memory. |
| **Namespacing** | Public functions have an `FB_` prefix. Defining `NO_NAMESPACE` before including `framebuffer.h` exposes `static inline` aliases without the prefix (`move_cursor`, `set_BG_ALL`, …); `kmain.c` and `tui.c` do this. |
| **Two cursor implementations, chosen at compile time** | **Default:** the hardware VGA cursor via ports `0x3D4`/`0x3D5` (high byte command 14, low byte 15). **`EXPERIMENTAL=1`:** the makefile defines `FRAME_BUFFER_CUSTOM_CURSOR`, replacing it with a static struct (`row`, `col`, `index`) that tracks the position in software with no port I/O. |
| **Scrolling is explicit** | `FB_write_string` does not wrap or scroll. `FB_set_cursor_newline()` moves to the next row start and calls `FB_scroll()` (copy rows up, blank the last) when already on the bottom row. |
| **Debug line** | `FB_write_DEBUG_string()` writes `DEBUG: <text>` to the bottom row and then restores the cursor, so it never disturbs the screen's normal output position. |

### Keyboard

| Decision | Detail |
|----------|--------|
| **Layout** | US QWERTY, scan-code set 1, handled by a lookup `switch` in `keyboard_scan_code_to_ascii`. Returns `0` for anything unmapped. |
| **Key releases ignored** | Codes with bit 7 set are dropped. |
| **No modifier state** | There is no Shift/Caps/Ctrl handling, and numpad keys map to their digit/symbol regardless of Num Lock. |
| **Drain the controller** | The IRQ handler loops while the controller's output-buffer-full bit (port `0x64`, bit 0) is set, so bursts of keys are not lost. |
| **Special keys become control characters** | Backspace → `\b`, Enter → `\n`, Tab → `\t`, then dispatched to separate TUI callbacks. |

### Text UI (shell)

| Decision | Detail |
|----------|--------|
| **The screen is the line buffer** | `on_newline` reads the command back out of video memory between `FB_CMD_START_INDEX` (where the prompt ended) and the cursor, instead of keeping a separate input buffer. |
| **Backspace cannot erase the prompt** | The cursor is clamped to `FB_CMD_START_INDEX`. |
| **In-place tokenising** | The line is split on spaces by overwriting them with `\0` and storing pointers in `argv` (up to 32 arguments), like a minimal shell. |
| **Table-driven commands** | `TUI_app_table[]` maps `cmd` → callback → usage string. Adding a command means adding a row; `help` is generated from the same table. |
| **Uniform command signature** | `ERR_t TUI_CMD_<name>(const int argc, char *argv[])`. |
| **Tab completion** | Prefix-matches the typed text against the table and rewrites the line with the first match. |
| **Look and feel** | Prompt is `~:>`; initial colours are white on dark grey. |
| **Every command echoes to the debug line** | `on_newline` writes the raw line to the bottom row with `FB_write_DEBUG_string`. |

### Build system

| Decision | Detail |
|----------|--------|
| **Recursive source discovery** | `find` collects every `*.c` and `*.asm` under `source/`; object paths mirror the source tree in `build/`. New files need no makefile edits. |
| **Include path from the tree** | Every directory under `include/` is added with `-I`, so headers are included by name only. |
| **Link order** | `loader.o` is placed first, other assembly next, then C objects. The linker script's `ENTRY(loader)` defines the entry point regardless. |
| **ISO built with GRUB legacy** | `genisoimage` with `stage2_eltorito` as the El Torito boot image (`-no-emul-boot`, `-boot-load-size 4`, `-boot-info-table`). `menu.lst` has `default=0`, `timeout=0`, so it boots straight into the kernel with the module. |
| **QEMU** | `-m 32`, `-boot d -cdrom os.iso`, CPU trace to `logQ.txt`, `-no-reboot` on the curses target so a triple fault stops the machine instead of looping, and the monitor on telnet port `45454`. |
| **Ignored by git** | `build/*`, `os.iso`, `iso/boot/kernel.elf`, `logQ.txt`. |

---

## Framebuffer API reference

```c
#include "framebuffer.h"
```

To drop the `FB_` prefix:

```c
#define NO_NAMESPACE
#include "framebuffer.h"
```

### Types and constants

| Name | Brief |
|------|-------|
| `FB_COLOUR` | Enum of the 16 VGA text colours (`BLACK`…`WHITE`) |
| `FrameBuffer` | Packed cell: `asci_char` + `FG_BG` byte |
| `FRAME_BUFFER_START` | `0xC00B8000` |
| `FB_MAX_COL` / `FB_MAX_ROW` | `80` / `25` |

### Endpoints

| Category | Function | Parameters | Returns | Description |
|---|---|---|---|---|
| Cursor | `FB_move_cursor` | `unsigned short pos` | `void` | Moves the cursor to a linear cell index. |
| Cursor | `FB_move_cursor_row_col` | `unsigned int col`, `unsigned int row` | `void` | Moves the cursor to a column/row (wraps via modulo). |
| Cursor | `FB_get_cursor` | none | `unsigned short` | Returns the current cursor index. |
| Cursor | `FB_increment_cursor` | none | `void` | Moves the cursor forward one cell. |
| Cursor | `FB_decrement_cursor` | none | `void` | Moves the cursor back one cell. |
| Cursor | `FB_get_current_row` | none | `int` | Returns the cursor's row. |
| Cursor | `FB_set_cursor_newline` | none | `void` | Moves to the start of the next row, scrolling if on the last row. |
| Output | `FB_write_string` | `const char *buff`, `unsigned int length` | `void` | Writes `length` characters at the cursor, advancing it. Does not wrap or scroll. |
| Output | `FB_write_DEBUG_string` | `const char *buff`, `unsigned int length` | `void` | Writes `DEBUG: <buff>` on the bottom row and restores the cursor. |
| Output | `FB_scroll` | none | `void` | Shifts all rows up one and blanks the bottom row. |
| FG colour | `FB_set_FG_ALL` | `FB_COLOUR c` | `void` | Foreground of every cell. |
| FG colour | `FB_set_FG_CELL` | `FB_COLOUR c`, `unsigned int col`, `unsigned int row` | `void` | Foreground of one cell by column/row. |
| FG colour | `FB_set_FG_CELL_INDEX` | `FB_COLOUR c`, `unsigned int index` | `void` | Foreground of one cell by linear index. |
| BG colour | `FB_set_BG_ALL` | `FB_COLOUR c` | `void` | Background of every cell. |
| BG colour | `FB_set_BG_CELL` | `FB_COLOUR c`, `unsigned int col`, `unsigned int row` | `void` | Background of one cell by column/row. |
| BG colour | `FB_set_BG_CELL_INDEX` | `FB_COLOUR c`, `unsigned int index` | `void` | Background of one cell by linear index. |
| Character | `FB_set_CHAR_ALL` | `char c` | `void` | Character of every cell. |
| Character | `FB_set_CHAR_CELL` | `char c`, `unsigned int col`, `unsigned int row` | `void` | Character of one cell by column/row. |
| Character | `FB_set_CHAR_CELL_INDEX` | `char c`, `unsigned int index` | `void` | Character of one cell by linear index. |

### Internal (not part of the public API)

| Function | Parameters | Returns | Description |
|---|---|---|---|
| `FB_ROW_COL_TO_INDEX` | `unsigned int col`, `unsigned int row` | `int` | `static` helper converting col/row to a linear index, with modulo wrapping on both axes. |

---

## Interrupt handlers

Interrupts are set up in `interrupts.c`, which builds the IDT, remaps the PICs and forwards each interrupt to a callback you register (type in `interrupt_callbacks.h`).

### How it works

1. `interrupts_install_idt()` fills in the IDT entries and loads the table with `load_idt()`.
2. The PICs are remapped, all IRQs are masked, then the keyboard (IRQ1) is unmasked.
3. When an interrupt fires, the assembly stub calls `interrupt_handler()`, which switches on the vector and calls the matching callback.

The table has 256 descriptors; each is a 32-bit interrupt gate (present, selector `0x08`). DPL is `0` for hardware vectors and `3` for the syscall vector.

### Supported interrupts

| Vector | Source | DPL | Handling |
|--------|--------|-----|----------|
| 33 (`0x21`) | Keyboard (IRQ1) | 0 | `callbacks.keyboard_event()` |
| 128 (`0x80`) | System call | 3 | Gate installed; no handler logic yet (falls into `default`) |

Any other vector is ignored by the default case.

### Usage

```c
#include "interrupts.h"
#include "interrupt_callbacks.h"

static void on_keyboard(u32int interrupt)
{
    // read the scancode, handle it, then pic_acknowledge(interrupt)
}

void kernel_setup(void)
{
    Interrupt_callbacks cbs = {
        .keyboard_event = on_keyboard,
    };

    interrupts_cb_config(&cbs);
    interrupts_install_idt();
}
```

`interrupts_cb_config()` copies the struct, so it doesn't need to outlive the call. The callback is responsible for acknowledging the PIC.

### Adding a new interrupt

1. Add a vector define in `interrupts.c` (e.g. `#define INTERRUPTS_TIMER 32`).
2. Add a callback field to `Interrupt_callbacks` in `interrupt_callbacks.h`.
3. Add a stub in `interupt_asm.asm` (`no_error_code_interrupt_handler <n>` or `error_code_interrupt_handler <n>`), declare it in `interrupts.h`, and register it with `interrupts_init_descriptor()` in `interrupts_install_idt()`.
4. Add a `case` to the switch in `interrupt_handler()`.
5. Unmask the IRQ on the PIC.

---

## TUI commands

Commands are rows in `TUI_app_table` (`include/tui/tui_apps.h`), implemented in `source/tui/tui_apps.c`.

| Command | Description | Usage |
|---------|-------------|-------|
| `bg` | Set the background colour of the whole screen | `bg <color>` |
| `fg` | Set the foreground colour of the whole screen | `fg <color>` |
| `clear` | Clear the screen | `clear` |
| `help` | List commands, or show usage for one | `help [cmd]` |
| `shutdown` | Power off (QEMU ACPI port `0x604`) | `shutdown` |

Each command is `ERR_t TUI_CMD_<name>(const int argc, char *argv[])`; `argv[0]` is the command name, and the return value is `ERR_NONE` on success or an error code.

### Adding a command

1. Implement `TUI_CMD_<name>` in `tui_apps.c` and declare it in `tui_apps.h`.
2. Add an entry to the `TUI_app_table_Index` enum and a row to `TUI_app_table` with a usage string.
3. Add a row to the table above.

### `bg` and `fg`

```
bg <color>
fg <color>
```

Example: `bg blue`, `fg light-grey`.

| Standard | Light / bright |
|----------|----------------|
| `black` | `light-grey` |
| `blue` | `light-blue` |
| `green` | `light-green` |
| `cyan` | `light-cyan` |
| `red` | `light-red` |
| `magenta` | `light-magenta` |
| `brown` | `light-brown` |
| `dark-grey` | `white` |

Colours are looked up in `TUI_CMD_bg_opts[]` / `TUI_CMD_fg_opts[]`. Each entry holds `opt_str` (the name typed), `opt_cb` (`FB_set_BG_ALL` or `FB_set_FG_ALL`) and `opt_value` (the `FB_COLOUR`). The command checks `argc == 2`, then compares `argv[1]` with each `opt_str` using `strcmp`.

New colours cannot be added: the VGA text buffer is limited to these 16.

| Return value | Meaning |
|--------------|---------|
| `ERR_NONE` | Colour applied |
| `ERR_GENERIC` | Wrong argument count or unknown colour (usage message printed) |

Dependencies: `tui_apps.h`, `framebuffer.h` (`FB_set_BG_ALL`, `FB_set_FG_ALL`, `FB_write_string`, `FB_COLOUR`), `kstring.h` (`strcmp`, `strlen`).

---

## Self-tests

`kernel_main` runs three tests before starting the shell, printing pass/fail lines to the framebuffer:

| Test | What it proves |
|------|----------------|
| `kmap_test` | Two slots mapped to the same frame alias each other; remapping a slot to another frame takes effect (TLB flushed) without touching the first frame. |
| `page_test` | `pd_create` + `map_page` build a working address space: a value written through a kmap alias reads back at the new virtual address after loading the new CR3. |
| `k_malloc_test` | Allocations land at the expected heap addresses, spanning pages works, headers keep their magic value, and neighbouring blocks do not overlap. (Address checks are only valid if it is the first heap use.) |

---

## Known limitations

These are accepted trade-offs of the current design or work still to be done.

- `k_malloc` never frees; the free list fields in `mem_block_t` are unused.
- kmap has two global slots and is not reentrant.
- The kernel stack is a single 4 KiB page, shared by every ring 3 → ring 0 transition.
- Kernel PDEs are copied by `pd_create()` at creation time, so kernel page tables created *afterwards* (e.g. heap growth into a new PDE) will not appear in address spaces that already exist.
- The bitmap covers 3 GiB of physical memory; the allocator also does not guard against a memory map entry above that.
- The `0x80` syscall gate exists but no syscall is implemented.
- The keyboard callback is registered in `tui_start()`, after interrupts are enabled, so a key press during the self-tests would call an unset callback.
- `bg`/`fg` print "use `bg -h`", but `-h` is not implemented.
- The VFS in `file_system.c` is not compiled.

nasm -f bin modules/program.asm -o iso/modules/program