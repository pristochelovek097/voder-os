/* Voder OS - ELF Loader Implementation */

#include "include/elf.h"
#include "include/process.h"
#include "include/pagetable.h"
#include "include/pmm.h"
#include "include/cpu.h"
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* Higher Half Direct Map offset */
#define HHDM_OFFSET 0xFFFF800000000000ULL

/* ELF relocation types we support for static PIE images */
#define R_X86_64_NONE      0
#define R_X86_64_RELATIVE  8

/* SHT_RELA is defined in elf.h */
/* ASLR window for PIE load base: 256MB .. 1GB, 4K granularity */
#define USER_IMAGE_MIN   0x0000000010000000ULL
#define USER_IMAGE_SPAN  0x0000000030000000ULL

/* External functions */
extern void serial_write(const char *str);
extern void *kmalloc(size_t size);

/* Memory operations */
static void *memcpy(void *dest, const void *src, size_t n) {
    uint8_t *d = dest;
    const uint8_t *s = src;
    for (size_t i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dest;
}

static void *memset(void *dest, int c, size_t n) {
    uint8_t *d = dest;
    for (size_t i = 0; i < n; i++) {
        d[i] = (uint8_t)c;
    }
    return dest;
}

/**
 * Validate ELF file header
 * Returns 0 on success, -1 on error
 */
int elf_validate(const uint8_t *elf_data) {
    if (!elf_data) {
        serial_write("[ELF] Error: NULL ELF data\n");
        return -1;
    }
    
    const elf64_ehdr_t *ehdr = (const elf64_ehdr_t *)elf_data;
    
    /* Check ELF magic number */
    if (ehdr->e_ident[0] != ELFMAG0 ||
        ehdr->e_ident[1] != ELFMAG1 ||
        ehdr->e_ident[2] != ELFMAG2 ||
        ehdr->e_ident[3] != ELFMAG3) {
        serial_write("[ELF] Error: Invalid ELF magic number\n");
        return -1;
    }
    
    /* Check ELF class (64-bit) */
    if (ehdr->e_ident[4] != ELFCLASS64) {
        serial_write("[ELF] Error: Not a 64-bit ELF file\n");
        return -1;
    }
    
    /* Check data encoding (little endian) */
    if (ehdr->e_ident[5] != ELFDATA2LSB) {
        serial_write("[ELF] Error: Not little endian\n");
        return -1;
    }
    
    /* Check ELF version */
    if (ehdr->e_ident[6] != EV_CURRENT) {
        serial_write("[ELF] Error: Invalid ELF version\n");
        return -1;
    }
    
    /* Check machine type (x86-64) */
    if (ehdr->e_machine != EM_X86_64) {
        serial_write("[ELF] Error: Not an x86-64 executable\n");
        return -1;
    }
    
    /* Check file type (executable) */
    if (ehdr->e_type != ET_EXEC && ehdr->e_type != ET_DYN) {
        serial_write("[ELF] Error: Not an executable file\n");
        return -1;
    }
    
    serial_write("[ELF] Validation successful\n");
    return 0;
}

/**
 * Get entry point address from ELF file
 */
uint64_t elf_get_entry(const uint8_t *elf_data) {
    if (!elf_data) {
        return 0;
    }
    
    const elf64_ehdr_t *ehdr = (const elf64_ehdr_t *)elf_data;
    return ehdr->e_entry;
}

/**
 * Load ELF file into memory
 * Returns 0 on success, -1 on error
 * Sets entry_point to the program entry address
 */
int elf_load(const uint8_t *elf_data, uint64_t *entry_point) {
    if (!elf_data || !entry_point) {
        serial_write("[ELF] Error: Invalid parameters\n");
        return -1;
    }
    
    /* Validate ELF file */
    if (elf_validate(elf_data) != 0) {
        return -1;
    }
    
    const elf64_ehdr_t *ehdr = (const elf64_ehdr_t *)elf_data;
    
    serial_write("[ELF] Loading executable...\n");
    serial_write("[ELF] Entry point from ELF: ");
    /* TODO: Add hex printing */
    serial_write("\n");
    
    /* Get program headers */
    const elf64_phdr_t *phdr = (const elf64_phdr_t *)(elf_data + ehdr->e_phoff);
    
    /* For testing, we'll just validate the structure without actually loading
     * In a real implementation, we would:
     * 1. Allocate physical pages for each PT_LOAD segment
     * 2. Map them to the virtual addresses specified in the ELF
     * 3. Copy the segment data
     * 4. Set proper page permissions (read/write/execute)
     * 5. Switch to user mode before jumping to entry point
     */
    
    serial_write("[ELF] Scanning program headers...\n");
    int load_segments = 0;
    
    /* Count and validate PT_LOAD segments */
    for (uint16_t i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type == PT_LOAD) {
            load_segments++;
            serial_write("[ELF] Found PT_LOAD segment\n");
            
            /* Note: We're not actually loading into memory yet
             * This would require proper virtual memory management
             * and user mode setup, which we'll implement later
             */
        }
    }
    
    if (load_segments == 0) {
        serial_write("[ELF] Error: No loadable segments found\n");
        return -1;
    }
    
    *entry_point = ehdr->e_entry;
    serial_write("[ELF] Load validation complete\n");
    
    return 0;
}

/**
 * Execute ELF program
 * Jumps to entry point and starts execution
 */
void elf_execute(uint64_t entry_point) {
    serial_write("[ELF] Jumping to entry point...\n");
    
    /* Jump to entry point */
    void (*entry_func)(void) = (void (*)(void))entry_point;
    entry_func();
    
    /* If we return here, the program exited */
    serial_write("[ELF] Program exited\n");
}

/**
 * Copy bytes into a process address space through the HHDM, splitting at
 * page boundaries. Used for applying dynamic relocations before user mode.
 */
static int user_write(process_t *proc, uint64_t vaddr, const void *src, size_t len) {
    const uint8_t *s = (const uint8_t *)src;
    while (len > 0) {
        uint64_t page_virt = vaddr & ~0xFFFULL;
        uint64_t offset = vaddr & 0xFFF;
        uint64_t chunk = PAGE_SIZE - offset;
        if (chunk > len) chunk = len;

        uint64_t phys = pagetable_virt_to_phys(proc->regs.cr3, page_virt);
        if (phys == 0) {
            serial_write("[ELF] ERROR: relocation target not mapped\n");
            return -1;
        }

        memcpy((uint8_t *)(phys + HHDM_OFFSET + offset), s, chunk);
        vaddr += chunk;
        s += chunk;
        len -= chunk;
    }
    return 0;
}

/**
 * Apply static-PIE relocations (R_X86_64_RELATIVE) from every SHT_RELA
 * section. The kernel does this before ring 3, so userland needs no
 * self-relocation stub and PIE images can be placed at a random base.
 */
static int apply_relative_relocations(process_t *proc, const uint8_t *elf_data,
                                      uint64_t load_bias) {
    const elf64_ehdr_t *ehdr = (const elf64_ehdr_t *)elf_data;

    if (ehdr->e_shoff == 0 || ehdr->e_shnum == 0 ||
        ehdr->e_shentsize < sizeof(elf64_shdr_t)) {
        return 0;
    }

    int applied = 0;
    for (uint16_t i = 0; i < ehdr->e_shnum; i++) {
        const elf64_shdr_t *sh = (const elf64_shdr_t *)
            (elf_data + ehdr->e_shoff + (uint64_t)i * ehdr->e_shentsize);
        if (sh->sh_type != SHT_RELA || sh->sh_size == 0) continue;

        uint64_t entsize = sh->sh_entsize ? sh->sh_entsize : sizeof(elf64_rela_t);
        if (entsize < sizeof(elf64_rela_t)) continue;
        uint64_t count = sh->sh_size / entsize;

        for (uint64_t j = 0; j < count; j++) {
            const elf64_rela_t *rel = (const elf64_rela_t *)
                (elf_data + sh->sh_offset + j * entsize);
            uint32_t type = (uint32_t)(rel->r_info & 0xFFFFFFFFu);

            if (type == R_X86_64_NONE) continue;
            if (type != R_X86_64_RELATIVE) {
                serial_write("[ELF] ERROR: unsupported relocation type\n");
                return -1;
            }

            uint64_t target = load_bias + rel->r_offset;
            uint64_t value = load_bias + rel->r_addend;
            if (user_write(proc, target, &value, sizeof(value)) != 0) {
                return -1;
            }
            applied++;
        }
    }

    if (applied > 0) {
        serial_write("[ELF] Applied static-PIE relocations\n");
    }
    return 0;
}


/**
 * Load ELF file into process memory
 * 1. Validates the ELF file
 * 2. Creates process address space
 * 3. Picks a random load bias for ET_DYN (static PIE) images
 * 4. Loads all PT_LOAD segments with W^X page permissions
 * 5. Applies R_X86_64_RELATIVE relocations
 * 6. Sets up a randomized, non-executable user stack
 * 7. Sets entry point in process registers
 *
 * Returns 0 on success, -1 on error
 */
int elf_load_process(process_t *proc, const uint8_t *elf_data) {
    if (!proc || !elf_data) {
        serial_write("[ELF] Error: Invalid parameters\n");
        return -1;
    }
    
    /* Validate ELF file */
    if (elf_validate(elf_data) != 0) {
        serial_write("[ELF] Error: ELF validation failed\n");
        return -1;
    }
    
    const elf64_ehdr_t *ehdr = (const elf64_ehdr_t *)elf_data;

    /* Static PIE images get a random load base; classic ET_EXEC images keep
       their fixed link address for backwards compatibility. */
    uint64_t load_bias = 0;
    if (ehdr->e_type == ET_DYN) {
        uint64_t pages = USER_IMAGE_SPAN / PAGE_SIZE;
        load_bias = USER_IMAGE_MIN + random_range(pages) * PAGE_SIZE;
        proc->load_bias = load_bias;
        serial_write("[ASLR] PIE load bias: ");
        char hexbuf[19];
        static const char hexd[] = "0123456789ABCDEF";
        hexbuf[0] = '0'; hexbuf[1] = 'x';
        for (int i = 0; i < 16; i++) {
            hexbuf[2 + i] = hexd[(load_bias >> (60 - i * 4)) & 0xF];
        }
        hexbuf[18] = '\0';
        serial_write(hexbuf);
        serial_write("\n");
    }

    serial_write("[ELF] Loading ELF into process memory...\n");
    
    /* Setup process address space (creates new page tables) */
    if (process_setup_address_space(proc) != 0) {
        serial_write("[ELF] Error: Failed to setup address space\n");
        return -1;
    }
    
    serial_write("[ELF] Address space created\n");
    
    /* Get program headers */
    const elf64_phdr_t *phdr = (const elf64_phdr_t *)(elf_data + ehdr->e_phoff);
    
    /* Load each PT_LOAD segment */
    int segments_loaded = 0;
    for (uint16_t i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type != PT_LOAD) {
            continue;
        }
        if (phdr[i].p_memsz == 0) {
            continue; /* empty data segment */
        }
        
        serial_write("[ELF] Loading PT_LOAD segment\n");
        
        uint64_t virt_addr = phdr[i].p_vaddr + load_bias;
        uint64_t file_size = phdr[i].p_filesz;
        uint64_t mem_size = phdr[i].p_memsz;
        uint32_t flags = phdr[i].p_flags;
        
        /* Calculate number of pages needed */
        uint64_t start_page = virt_addr & ~0xFFF;
        uint64_t end_page = (virt_addr + mem_size + 0xFFF) & ~0xFFF;
        uint64_t num_pages = (end_page - start_page) / PAGE_SIZE;
        
        /* Convert ELF flags to page table flags */
        uint64_t page_flags = PTE_PRESENT | PTE_USER;
        if (flags & PF_W) {
            page_flags |= PTE_WRITE;
        }
        if (!(flags & PF_X)) {
            page_flags |= PTE_NX;
        }
        
        /* Allocate and map pages for this segment */
        for (uint64_t j = 0; j < num_pages; j++) {
            uint64_t page_virt = start_page + (j * PAGE_SIZE);
            uint64_t page_phys = pmm_alloc_page();
            
            if (page_phys == 0) {
                serial_write("[ELF] Error: Failed to allocate physical page\n");
                process_destroy_address_space(proc);
                return -1;
            }
            
            /* Map the page in process address space */
            if (process_map_page(proc, page_virt, page_phys, page_flags) != 0) {
                serial_write("[ELF] Error: Failed to map page\n");
                pmm_free_page(page_phys);
                process_destroy_address_space(proc);
                return -1;
            }
            
            /* Zero the page using HHDM */
            uint8_t *page_ptr = (uint8_t *)(page_phys + HHDM_OFFSET);
            memset(page_ptr, 0, PAGE_SIZE);
        }
        
        /* Copy segment data from ELF file to process memory */
        if (file_size > 0) {
            const uint8_t *src = elf_data + phdr[i].p_offset;
            
            /* Copy data page by page using HHDM */
            uint64_t bytes_copied = 0;
            while (bytes_copied < file_size) {
                uint64_t copy_virt = virt_addr + bytes_copied;
                uint64_t page_virt = copy_virt & ~0xFFF;
                uint64_t page_offset = copy_virt & 0xFFF;
                
                /* Get physical address of the page */
                uint64_t page_phys = pagetable_virt_to_phys(proc->regs.cr3, page_virt);
                if (page_phys == 0) {
                    serial_write("[ELF] Error: Page not mapped\n");
                    process_destroy_address_space(proc);
                    return -1;
                }
                
                /* Calculate how much to copy in this page */
                uint64_t bytes_in_page = PAGE_SIZE - page_offset;
                uint64_t bytes_to_copy = file_size - bytes_copied;
                if (bytes_to_copy > bytes_in_page) {
                    bytes_to_copy = bytes_in_page;
                }
                
                /* Copy data using HHDM */
                uint8_t *dst = (uint8_t *)(page_phys + HHDM_OFFSET + page_offset);
                memcpy(dst, src + bytes_copied, bytes_to_copy);
                
                bytes_copied += bytes_to_copy;
            }
        }
        
        segments_loaded++;
        serial_write("[ELF] Segment loaded\n");
    }
    
    if (segments_loaded == 0) {
        serial_write("[ELF] Error: No loadable segments found\n");
        process_destroy_address_space(proc);
        return -1;
    }
    
    serial_write("[ELF] All segments loaded\n");
    
    /* Resolve static-PIE relocations now that every segment is in memory. */
    if (apply_relative_relocations(proc, elf_data, load_bias) != 0) {
        serial_write("[ELF] Error: Relocation failed\n");
        process_destroy_address_space(proc);
        return -1;
    }
    
    /* Setup user stack */
    if (process_setup_user_stack(proc) != 0) {
        serial_write("[ELF] Error: Failed to setup user stack\n");
        process_destroy_address_space(proc);
        return -1;
    }
    
    serial_write("[ELF] User stack created\n");
    
    /* Set entry point */
    proc->regs.rip = ehdr->e_entry + load_bias;
    
    /* Set initial RFLAGS (interrupts enabled, IOPL=0) */
    proc->regs.rflags = 0x202;
    
    /* Setup initial kernel stack for context switch */
    uint64_t *stack = (uint64_t *)proc->kernel_stack_base;
    
    *(--stack) = 0x23;          /* SS: User data segment with RPL=3 */
    *(--stack) = proc->user_stack;
    *(--stack) = 0x202;         /* RFLAGS: IF=1 */
    *(--stack) = 0x1B;          /* CS: User code segment with RPL=3 */
    *(--stack) = proc->regs.rip;/* RIP: biased ELF entry point */
    
    /* Simulate 15 general purpose registers pushed by irq0_handler */
    for (int i = 0; i < 15; i++) {
        *(--stack) = 0;
    }
    
    proc->kernel_stack = (uint64_t)stack;
    
    serial_write("[ELF] Process ready for execution\n");
    
    return 0;
}
