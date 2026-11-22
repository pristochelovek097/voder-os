# Voder OS Architecture

## Overview

Voder OS is a Unix-compatible operating system designed as a hybrid between FreeBSD and Linux philosophies. It targets x86_64 architecture and uses the Limine bootloader.

## Memory Layout

### Virtual Memory Map

```
0xFFFFFFFF80000000 - 0xFFFFFFFFFFFFFFFF : Kernel Space (higher half)
0xFFFFFFFF80000000 - 0xFFFFFFFF80200000 : Kernel Code and Data
0xFFFF800000000000 - 0xFFFF8FFFFFFFFFFF : HHDM (Higher Half Direct Map)
0x0000000000000000 - 0x00007FFFFFFFFFFF : User Space
```

### Physical Memory

- **Page Size**: 4096 bytes (4 KB)
- **Allocator**: Bitmap-based physical memory manager
- **Heap**: Simple bump allocator (1 MB initial size)

## Kernel Components

### Boot Process

1. **BIOS/UEFI** loads Limine bootloader from ISO
2. **Limine** parses `limine.cfg` and loads kernel ELF
3. **Limine** sets up:
   - Long mode (64-bit)
   - Higher half kernel mapping
   - HHDM for physical memory access
   - Initial page tables
4. **Limine** jumps to `kernel_start` in `boot.asm`
5. **boot.asm** sets up stack and calls `kernel_main()`
6. **kernel_main()** initializes subsystems

### Subsystems

#### 1. Terminal Driver (`kernel/terminal.c`)

- VGA text mode (80x25)
- Color support
- Scrolling
- HHDM-aware memory access

#### 2. Memory Management

**Physical Memory Manager** (`kernel/pmm.c`):
- Bitmap allocator
- Page-granular allocation
- Tracks usable/reserved memory from bootloader

**Virtual Memory Manager** (`kernel/vmm.c`):
- Simple heap allocator
- `kmalloc()` / `kfree()` interface
- Future: Page table management

#### 3. Interrupt Handling

**IDT** (`kernel/idt.c`):
- 256 interrupt gates
- Exception handlers (0-31)
- IRQ handlers (32-47)

**ISR/IRQ** (`kernel/isr.asm`, `kernel/interrupt.c`):
- Assembly stubs for context saving
- C handlers for processing
- PIC remapping (IRQ 0-15 → INT 32-47)

### File Structure

```
voder/
├── kernel/
│   ├── include/
│   │   ├── kernel.h       # Main kernel header
│   │   └── limine.h       # Limine protocol definitions
│   ├── boot.asm           # Assembly entry point
│   ├── kernel.c           # Kernel main and initialization
│   ├── terminal.c         # VGA terminal driver
│   ├── pmm.c              # Physical memory manager
│   ├── vmm.c              # Virtual memory manager
│   ├── idt.c              # Interrupt descriptor table
│   ├── isr.asm            # Interrupt service routines
│   ├── interrupt.c        # Interrupt handlers
│   └── linker.ld          # Linker script
├── libc/
│   ├── include/
│   │   ├── string.h       # String function declarations
│   │   ├── stddef.h       # Standard definitions
│   │   ├── stdint.h       # Integer types
│   │   └── stdbool.h      # Boolean type
│   └── string.c           # String function implementations
├── Makefile               # Build system
├── limine.cfg             # Bootloader configuration
├── build.sh               # Build script
├── run.sh                 # QEMU run script
└── README.md              # Project documentation
```

## Binary Format

### Kernel ELF

- **Format**: ELF64
- **Entry Point**: `kernel_start` (defined in boot.asm)
- **Load Address**: 0xFFFFFFFF80000000
- **Sections**:
  - `.text` - Code (R+X)
  - `.rodata` - Read-only data (R)
  - `.data` - Initialized data (R+W)
  - `.bss` - Uninitialized data (R+W)
  - `.requests` - Limine protocol requests

### User Programs (Future)

- **Format**: ELF64
- **Load Address**: User space (< 0x00007FFFFFFFFFFF)
- **Dynamic Linking**: Not yet implemented

## Limine Protocol

### Requests

The kernel uses Limine protocol v2 with the following requests:

1. **Base Revision** - Protocol version check
2. **Memory Map** - Physical memory layout
3. **HHDM** - Higher half direct map offset
4. **Framebuffer** - Graphics (future use)

### Request Structure

Requests are placed in special sections:
- `.requests_start_marker` - Start marker
- `.requests` - Actual requests
- `.requests_end_marker` - End marker

## Interrupt Handling

### Exception Vectors (0-31)

- 0: Division by Zero
- 6: Invalid Opcode
- 8: Double Fault
- 13: General Protection Fault
- 14: Page Fault
- etc.

### IRQ Mapping (32-47)

- 32 (IRQ 0): Timer
- 33 (IRQ 1): Keyboard
- 34-39 (IRQ 2-7): Other devices
- 40-47 (IRQ 8-15): Secondary PIC

## Future Architecture

### Process Management

- Task structure with registers, page tables
- Round-robin scheduler
- Context switching via timer interrupt

### System Calls

- `syscall` instruction (x86_64)
- System call table
- User/kernel mode switching

### Filesystem

- VFS layer
- In-memory filesystem (tmpfs-like)
- File descriptor table per process

### IPC

- Pipes
- Signals
- Shared memory (future)

## Design Principles

1. **Simplicity**: Keep implementations straightforward
2. **Unix Philosophy**: Small, composable components
3. **Modularity**: Clear separation of subsystems
4. **Learning**: Code is documented for educational purposes
5. **Compatibility**: Unix-like interfaces where possible

## Performance Considerations

- Bitmap allocator: O(n) allocation time
- Simple heap: No fragmentation handling
- No caching yet
- No SMP support yet

## Security

Currently minimal:
- No user/kernel separation enforcement
- No ASLR
- No stack canaries
- No DEP/NX (future)

This is a learning OS, not production-ready.
