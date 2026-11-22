# User Mode Implementation Status

## Overview
This document tracks the implementation of user mode (ring 3) execution for Voder OS, which is required to run userspace programs like init.

## Current Status

### ✅ Completed
1. **ELF Loader** - Can parse and validate ELF binaries
2. **Init System** - init.elf is embedded and validated
3. **System Calls** - Basic syscall interface implemented
4. **VFS/RAMFS** - Virtual filesystem ready for userspace

### 🚧 In Progress
1. **GDT with User Segments** - Code written but disabled due to crashes
2. **TSS for Privilege Switching** - Code written but not tested

### ❌ Not Started
1. **Page Table Management** - Need per-process page tables
2. **Process Address Space** - Need to map ELF into process memory
3. **User Stack Setup** - Need to allocate and map user stack
4. **Context Switch to User Mode** - Need to switch CPU to ring 3
5. **User Mode Testing** - Need to actually execute init in user mode

## Technical Details

### GDT/TSS Implementation (Deferred)

**Files Created:**
- `kernel/include/gdt.h` - GDT structures and definitions
- `kernel/gdt.c` - GDT and TSS initialization
- `kernel/gdt_asm.asm` - Assembly functions for loading GDT/TSS

**Issue:**
The system crashes when trying to reload the GDT while running. This is because:
1. Limine bootloader already set up a working GDT
2. Reloading GDT requires careful handling of segment registers
3. The far return mechanism to reload CS is tricky in 64-bit mode

**Solution:**
For now, we're using Limine's existing GDT. To properly implement user mode, we need to:
1. Either extend Limine's GDT with our TSS entry
2. Or implement GDT reloading more carefully (possibly during early boot)
3. Or use a different approach that doesn't require full GDT reload

### What's Needed for User Mode

#### 1. Page Table Management
- Create per-process page tables
- Map kernel space (higher half)
- Map user space (lower half)
- Handle page faults

#### 2. Process Address Space
- Allocate physical pages for process
- Map ELF segments into process address space
- Set up proper permissions (read/write/execute)
- Handle BSS section (zero-initialized data)

#### 3. User Stack
- Allocate pages for user stack
- Map stack into user address space
- Set up stack pointer for user mode

#### 4. Context Switch to User Mode
- Set up registers for user mode entry
- Use `iretq` to switch to ring 3
- Handle privilege level change
- Ensure proper segment selectors

#### 5. System Call Return
- Modify syscall handler to return to user mode
- Handle privilege level transitions
- Preserve user state across syscalls

## Next Steps

### Phase 1: Page Tables (High Priority)
1. Implement page table creation for processes
2. Add functions to map/unmap pages
3. Set up identity mapping for kernel
4. Test page table switching

### Phase 2: Process Memory (High Priority)
1. Modify ELF loader to map into process address space
2. Allocate and map user stack
3. Set up initial process state
4. Test memory isolation

### Phase 3: User Mode Entry (Medium Priority)
1. Implement context switch to ring 3
2. Set up proper segment selectors
3. Use iretq to enter user mode
4. Test with simple user program

### Phase 4: GDT/TSS (Low Priority)
1. Debug GDT reloading issue
2. Implement TSS for privilege switching
3. Test interrupt handling from user mode
4. Ensure proper stack switching

## Code Locations

### Existing Code
- `kernel/elf.c` - ELF loader (needs modification for process memory)
- `kernel/kernel_preemptive.c` - Main kernel (line 387-395: GDT init disabled)
- `kernel/include/process.h` - Process structure (needs page table pointer)

### New Code Needed
- `kernel/pagetable.c` - Page table management
- `kernel/include/pagetable.h` - Page table structures
- `kernel/usermode.c` - User mode entry/exit
- `kernel/include/usermode.h` - User mode functions

## Testing Strategy

1. **Test 1: Page Tables**
   - Create process page tables
   - Map kernel and user memory
   - Switch CR3 and verify access

2. **Test 2: ELF Loading**
   - Load init.elf into process memory
   - Verify segments are mapped correctly
   - Check permissions

3. **Test 3: User Mode Entry**
   - Set up minimal user context
   - Use iretq to enter ring 3
   - Execute simple instruction (e.g., syscall)

4. **Test 4: Full Init**
   - Load and execute init.elf
   - Verify syscalls work from user mode
   - Check process isolation

## References

- Intel 64 and IA-32 Architectures Software Developer's Manual, Volume 3
- OSDev Wiki: Paging, GDT, TSS, User Mode
- Limine Protocol Specification

## Notes

- x86-64 long mode uses 4-level paging (PML4)
- Segmentation is mostly flat in long mode, but still needed for privilege levels
- TSS is required for stack switching on privilege level changes
- User mode requires proper page table setup with user/supervisor bit
- System calls use SYSCALL/SYSRET instructions (already implemented)
