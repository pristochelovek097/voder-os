# Init System Implementation

## Overview
Successfully implemented a basic init system for Voder OS - the first userspace process that will be launched by the kernel.

## Implementation Date
2026-07-15

## Components

### 1. Init Program ([`userspace/init.c`](userspace/init.c))

The init process is a simple userspace program that demonstrates:
- System call usage from userspace
- Process initialization
- Main event loop

#### Key Features:
- **System call wrappers**: Direct syscall invocation using inline assembly
- **PID retrieval**: Gets and displays process ID
- **Status messages**: Periodic output to show it's running
- **Never exits**: Init runs forever (as it should)

#### System Calls Used:
- `SYS_WRITE` (1) - Write to file descriptor
- `SYS_GETPID` (5) - Get process ID
- `SYS_EXIT` (0) - Exit process (not used, but available)

#### Code Structure:
```c
void _start(void) {
    print("Voder OS Init Process\n");
    print("PID: ");
    
    long pid = sys_getpid();
    // Convert and print PID
    
    print("Init: System initialized\n");
    print("Init: Entering main loop\n");
    
    // Main loop - init never exits
    while (1) {
        if (counter % 1000000 == 0) {
            print("Init: Running...\n");
        }
        counter++;
    }
}
```

### 2. Linker Script ([`userspace/user.ld`](userspace/user.ld))

Custom linker script for userspace programs:
- **Load address**: 0x400000 (standard userspace address)
- **Sections**: .text, .rodata, .data, .bss
- **Discards**: .note*, .comment*, .eh_frame* (to avoid section overlap)

```ld
ENTRY(_start)

SECTIONS
{
    . = 0x400000;
    
    .text : { *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(.bss*) *(COMMON) }
    
    /DISCARD/ : {
        *(.note*)
        *(.comment*)
        *(.eh_frame*)
    }
}
```

### 3. Updated Build System ([`userspace/Makefile`](userspace/Makefile))

- Builds both `hello.elf` and `init.elf`
- Uses custom linker script (`user.ld`)
- Compiles with freestanding flags
- Static linking

### 4. Kernel Integration ([`kernel/kernel_preemptive.c`](kernel/kernel_preemptive.c))

- Embedded init.elf as C array (`kernel/init_elf.h`)
- Validates and loads init ELF after hello.elf test
- Reports success/failure

## Test Results

### Successful Tests:
✅ Init program compiles successfully
✅ ELF file created: `userspace/init.elf` (ELF 64-bit LSB executable, x86-64, statically linked)
✅ Converted to C array: `kernel/init_elf.h`
✅ Kernel validates init ELF successfully
✅ Kernel loads init ELF successfully
✅ Found 1 PT_LOAD segment
✅ System continues running stably after init load
✅ Scheduler continues working ([P1] [P2] [P3])

### Serial Output:
```
[INIT] Testing init process
[INIT] Validating embedded init.elf
[ELF] Validation successful
[INIT] Loading init ELF...
[ELF] Validation successful
[ELF] Loading executable...
[ELF] Entry point from ELF: 
[ELF] Scanning program headers...
[ELF] Found PT_LOAD segment
[ELF] Load validation complete
[INIT] Load: OK
[INIT] Execution deferred (need user mode setup)
[OK] Enabling interrupts
[OK] Interrupts enabled!
[OK] Starting main loop
[P1] [P2] [P3] ... (processes continue running)
```

## Current Status

### What Works:
- ✅ Init program compiles and links correctly
- ✅ ELF validation passes
- ✅ ELF structure parsing works
- ✅ System calls are defined and ready to use
- ✅ Init is embedded in kernel
- ✅ Kernel can validate and parse init ELF

### What's Not Implemented Yet:
- ❌ Actual execution of init (requires user mode)
- ❌ Virtual memory management for user processes
- ❌ User mode (ring 3) setup
- ❌ Process creation from ELF
- ❌ Context switching to user mode

## Init System Responsibilities

When fully implemented, init will:

1. **System Initialization**:
   - Mount filesystems
   - Initialize devices
   - Set up environment

2. **Process Management**:
   - Spawn system daemons
   - Reap zombie processes
   - Handle orphaned processes

3. **Service Management**:
   - Start/stop services
   - Monitor service health
   - Restart failed services

4. **Shutdown Handling**:
   - Graceful shutdown sequence
   - Stop all processes
   - Unmount filesystems

## Architecture

### Current Implementation (Validation Only):
```
Kernel Boot
    ↓
Initialize VFS
    ↓
Load init.elf (validate & parse)
    ↓
[Execution deferred]
    ↓
Continue with kernel processes
```

### Future Implementation (Full Execution):
```
Kernel Boot
    ↓
Initialize VFS
    ↓
Load init.elf into memory
    ↓
Setup user mode (ring 3)
    ↓
Create init process (PID 1)
    ↓
Switch to user mode
    ↓
Jump to init entry point
    ↓
Init runs in userspace
    ↓
Init spawns other processes
```

## Files Created/Modified

### Created:
- `userspace/init.c` - Init program source code
- `userspace/user.ld` - Linker script for userspace programs
- `userspace/init.elf` - Compiled init executable
- `kernel/init_elf.h` - Embedded init binary
- `INIT_SYSTEM_IMPLEMENTATION.md` - This documentation

### Modified:
- `userspace/Makefile` - Added init.elf target and linker script usage
- `kernel/kernel_preemptive.c` - Added init ELF validation and loading test

## Technical Details

### System Call Interface

Init uses inline assembly for system calls:
```c
static inline long syscall(long number, long arg1, long arg2, long arg3) {
    long ret;
    __asm__ volatile (
        "movq %1, %%rax\n"    // syscall number
        "movq %2, %%rdi\n"    // arg1
        "movq %3, %%rsi\n"    // arg2
        "movq %4, %%rdx\n"    // arg3
        "syscall\n"           // invoke syscall
        "movq %%rax, %0\n"    // return value
        : "=r"(ret)
        : "r"(number), "r"(arg1), "r"(arg2), "r"(arg3)
        : "rax", "rdi", "rsi", "rdx", "rcx", "r11", "memory"
    );
    return ret;
}
```

### Entry Point

Init uses `_start` as entry point (not `main`):
- No C runtime initialization
- No standard library
- Direct system call usage
- Freestanding environment

### Memory Layout

```
0x400000        - .text (code)
0x400000+N      - .rodata (read-only data)
0x400000+N+M    - .data (initialized data)
0x400000+N+M+K  - .bss (uninitialized data)
```

## Next Steps

To enable actual init execution:

1. **Implement User Mode**:
   - Setup GDT with user code/data segments
   - Configure TSS for privilege switching
   - Implement SYSRET for returning to user mode

2. **Virtual Memory Management**:
   - Create separate address space for init
   - Map init code/data to user space
   - Setup user stack
   - Configure page permissions (user accessible)

3. **Process Creation**:
   - Allocate process structure for init
   - Load ELF segments into process memory
   - Setup process context (registers, stack)
   - Set PID to 1

4. **Context Switching**:
   - Save kernel context
   - Load init context
   - Switch to ring 3
   - Jump to init entry point

5. **Process Management**:
   - Handle process exit
   - Implement wait/waitpid
   - Reap zombie processes
   - Handle signals

## Conclusion

The init system foundation is complete. The init program is written, compiled, and embedded in the kernel. The kernel can successfully validate and parse the init ELF file. The next major step is implementing user mode and virtual memory management to enable actual execution of init and other userspace programs.

**Status**: ✅ Init System Core Implementation Complete
**Next Task**: Implement user mode and virtual memory for process execution
