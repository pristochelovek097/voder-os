/* Voder OS - Process Management Implementation */

#include "include/process.h"
#include "include/pagetable.h"
#include "include/pmm.h"
#include "include/gdt.h"
#include <stddef.h>
#include <stdbool.h>

/* External functions */
extern void serial_write(const char *str);

/* External assembly function to enter user mode */
extern void enter_usermode(uint64_t rip, uint64_t rsp, uint64_t data_seg, uint64_t code_seg);

/* User space memory layout */
#define USER_STACK_TOP    0x00007FFFFFFF0000ULL  /* default top (randomized per process) */
#define USER_STACK_SIZE   (2 * 1024 * 1024)      /* 2MB stack */
#define USER_STACK_ASLR_PAGES 0x10000            /* 256MB randomization window */
#define USER_CODE_BASE    0x0000000000400000ULL  /* standard ELF load address */
#define USER_HEAP_BASE    0x0000000010000000ULL  /* 256MB - heap start */
#define HHDM_OFFSET       0xFFFF800000000000ULL  /* Higher half direct map offset */
#define MAX_PROCESSES     64                      /* Maximum number of processes */

/* Global process ID counter */
static uint32_t next_pid = 1;

/* Static process pool */
process_t process_pool[MAX_PROCESSES];
bool process_used[MAX_PROCESSES];
process_t *current_process = NULL;

/**
 * Create a new process
 * Allocates a process structure from static pool
 */
process_t *process_create(const char *name, void (*entry)(void)) {
    serial_write("[PROC] process_create() called\r\n");
    
    /* Find free process slot */
    serial_write("[PROC] Finding free process slot...\r\n");
    process_t *proc = NULL;
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (!process_used[i]) {
            proc = &process_pool[i];
            process_used[i] = true;
            serial_write("[PROC] Found free slot\r\n");
            break;
        }
    }
    
    if (proc == NULL) {
        serial_write("[PROC] ERROR: No free process slots\r\n");
        return NULL;
    }
    
    serial_write("[PROC] Process slot allocated, initializing structure...\r\n");
    
    /* Initialize process structure */
    serial_write("[PROC] Setting PID...\r\n");
    proc->pid = next_pid++;
    serial_write("[PROC] PID set\r\n");
    serial_write("[PROC] Setting state...\r\n");
    proc->state = PROCESS_READY;
    serial_write("[PROC] Setting priority...\r\n");
    proc->priority = 1;
    serial_write("[PROC] Setting time_slice...\r\n");
    proc->time_slice = 10;
    serial_write("[PROC] Setting next...\r\n");
    proc->next = NULL;
    serial_write("[PROC] Basic fields set\r\n");
    
    /* Copy process name */
    serial_write("[PROC] Copying process name...\r\n");
    int i = 0;
    if (name != NULL) {
        serial_write("[PROC] Name is not NULL, copying...\r\n");
        while (name[i] != '\0' && i < 31) {
            proc->name[i] = name[i];
            i++;
        }
        serial_write("[PROC] Name copied\r\n");
    } else {
        serial_write("[PROC] Name is NULL\r\n");
    }
    proc->name[i] = '\0';
    serial_write("[PROC] Name null-terminated\r\n");
    
    /* Initialize registers - zero them out */
    serial_write("[PROC] Initializing registers...\r\n");
    
    /* Zero out all registers using simple assignments */
    for (size_t j = 0; j < sizeof(registers_t) / sizeof(uint64_t); j++) {
        ((uint64_t*)&proc->regs)[j] = 0;
    }
    
    /* Set specific register values */
    proc->regs.rip = (uint64_t)entry;
    proc->regs.rflags = 0x202;  /* IF=1 (interrupts enabled) */
    
    serial_write("[PROC] Registers initialized\r\n");
    
    serial_write("[PROC] Setting stack pointers...\r\n");
    uint64_t kstack_phys = pmm_alloc_page();
    void* kstack = (void*)(kstack_phys + HHDM_OFFSET);
    uint64_t stack_top = (uint64_t)kstack + 4096;
    proc->kernel_stack = stack_top;
    proc->kernel_stack_base = (uint64_t)kstack + 4096;
    serial_write("[PROC] kernel_stack set\r\n");
    proc->user_stack = 0;
    proc->user_stack_top = 0;
    proc->load_bias = 0;
    serial_write("[PROC] user_stack set\r\n");
    
    serial_write("[PROC] Process created: ");
    serial_write(proc->name);
    serial_write("\r\n");
    
    return proc;
}

int process_is_alive(uint32_t pid) {
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (process_used[i] && process_pool[i].pid == pid && process_pool[i].state != PROCESS_TERMINATED) {
            return 1;
        }
    }
    return 0;
}

/**
 * Release resources of a terminated process:
 *   - all user pages (ELF, 2MB user stack) via the page table walk;
 *   - the very page tables;
 *   - the kernel stack page;
 *   - the slot in process_pool.
 * Previously, sys_exit only set state=TERMINATED — every spawn leaked ~2MB of
 * physical memory, and after dozens of launches the RAM ran out.
 * Call only from the scheduler, when the process is no longer current!
 */
void process_release(uint32_t pid) {
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (!process_used[i] || process_pool[i].pid != pid ||
            process_pool[i].state != PROCESS_TERMINATED) {
            continue;
        }

        process_t *proc = &process_pool[i];

        if (proc->regs.cr3 != 0) {
            pagetable_destroy_full(proc->regs.cr3);
            proc->regs.cr3 = 0;
        }

        if (proc->kernel_stack_base >= 4096) {
            /* kernel_stack_base — это виртуальный адрес (phys + HHDM + 4096),
               поэтому вычитаем и размер страницы, и HHDM-офсет. */
            pmm_free_page(proc->kernel_stack_base - 4096 - HHDM_OFFSET);
        }
        proc->kernel_stack = 0;
        proc->kernel_stack_base = 0;
        proc->user_stack = 0;

        process_used[i] = false;
        serial_write("[PROC] Released resources of pid ");
        char numbuf[12];
        int p = 0;
        uint32_t n = proc->pid;
        if (n == 0) numbuf[p++] = '0';
        while (n > 0) {
            numbuf[p++] = (char)('0' + (n % 10));
            n /= 10;
        }
        char revbuf[12];
        int r = 0;
        while (p > 0) revbuf[r++] = numbuf[--p];
        revbuf[r] = '\0';
        serial_write(revbuf);
        serial_write("\r\n");
        return;
    }
}

/**
 * Setup address space for a process
 * Creates a new page table hierarchy with kernel mappings cloned
 */
int process_setup_address_space(process_t *proc) {
    if (proc == NULL) {
        serial_write("[PROC] ERROR: NULL process pointer\r\n");
        return -1;
    }
    
    serial_write("[PROC] Setting up address space for process\r\n");
    
    /* Create new page table hierarchy */
    uint64_t pml4_phys = pagetable_create();
    if (pml4_phys == 0) {
        serial_write("[PROC] ERROR: Failed to create page table\r\n");
        return -1;
    }
    
    /* Store page table physical address in process CR3 */
    proc->regs.cr3 = pml4_phys;
    
    serial_write("[PROC] Address space created successfully\r\n");
    
    return 0;
}

/**
 * Destroy address space for a process
 * Frees all page tables (but not the mapped pages - those should be freed separately)
 */
void process_destroy_address_space(process_t *proc) {
    if (proc == NULL || proc->regs.cr3 == 0) {
        return;
    }
    
    serial_write("[PROC] Destroying address space\r\n");
    
    /* TODO: Walk page tables and free all allocated tables */
    /* For now, just free the PML4 */
    pagetable_free_page(proc->regs.cr3);
    proc->regs.cr3 = 0;
    
    serial_write("[PROC] Address space destroyed\r\n");
}

/**
 * Map a page into process address space
 */
int process_map_page(process_t *proc, uint64_t virt_addr, uint64_t phys_addr, uint64_t flags) {
    if (proc == NULL || proc->regs.cr3 == 0) {
        serial_write("[PROC] ERROR: Invalid process or no address space\r\n");
        return -1;
    }
    
    return pagetable_map(proc->regs.cr3, virt_addr, phys_addr, flags);
}

/**
 * Unmap a page from process address space
 */
int process_unmap_page(process_t *proc, uint64_t virt_addr) {
    if (proc == NULL || proc->regs.cr3 == 0) {
        serial_write("[PROC] ERROR: Invalid process or no address space\r\n");
        return -1;
    }
    
    pagetable_unmap(proc->regs.cr3, virt_addr);
    return 0;
}

/**
 * Allocate and map user stack for a process.
 * The stack top is randomized (ASLR), the page below the stack stays unmapped
 * as a guard page, and stack pages are mapped NX (no code execution).
 */
int process_setup_user_stack(process_t *proc) {
    if (proc == NULL || proc->regs.cr3 == 0) {
        serial_write("[PROC] ERROR: Invalid process or no address space\r\n");
        return -1;
    }
    
    serial_write("[PROC] Setting up user stack\r\n");
    
    extern uint64_t random_range(uint64_t max);
    uint64_t stack_top = USER_STACK_TOP -
                         random_range(USER_STACK_ASLR_PAGES) * PAGE_SIZE;
    stack_top &= ~0xFULL;

    /* Calculate number of pages needed for stack */
    uint64_t num_pages = USER_STACK_SIZE / 4096;
    uint64_t stack_bottom = stack_top - USER_STACK_SIZE;

    /* stack_bottom - PAGE_SIZE is the guard page: intentionally left unmapped. */

    /* Allocate and map stack pages */
    for (uint64_t i = 0; i < num_pages; i++) {
        uint64_t virt_addr = stack_bottom + (i * 4096);
        uint64_t phys_addr = pmm_alloc_page();
        
        if (phys_addr == 0) {
            serial_write("[PROC] ERROR: Failed to allocate stack page\r\n");
            return -1;
        }
        
        /* User + writable + non-executable (NX/DEP). */
        int ret = process_map_page(proc, virt_addr, phys_addr, 
                                   PTE_PRESENT | PTE_WRITE | PTE_USER | PTE_NX);
        if (ret != 0) {
            serial_write("[PROC] ERROR: Failed to map stack page\r\n");
            pmm_free_page(phys_addr);
            return -1;
        }
    }
    
    proc->user_stack_top = stack_top;
    proc->user_stack = stack_top;
    proc->regs.rsp = stack_top;
    
    serial_write("[PROC] User stack setup complete\r\n");
    
    return 0;
}

/**
 * Load ELF segment into process memory
 */
int process_load_segment(process_t *proc, uint64_t virt_addr, const void *data, 
                        uint64_t file_size, uint64_t mem_size, uint64_t flags) {
    (void)data;
    (void)file_size;
    if (proc == NULL || proc->regs.cr3 == 0) {
        serial_write("[PROC] ERROR: Invalid process or no address space\r\n");
        return -1;
    }
    
    serial_write("[PROC] Loading segment into process memory\r\n");
    
    /* Align addresses to page boundaries */
    uint64_t virt_start = virt_addr & ~0xFFFULL;
    uint64_t virt_end = (virt_addr + mem_size + 0xFFF) & ~0xFFFULL;
    uint64_t num_pages = (virt_end - virt_start) / 4096;
    
    /* Allocate and map pages for the segment */
    for (uint64_t i = 0; i < num_pages; i++) {
        uint64_t page_virt = virt_start + (i * 4096);
        uint64_t phys_addr = pmm_alloc_page();
        
        if (phys_addr == 0) {
            serial_write("[PROC] ERROR: Failed to allocate page for segment\r\n");
            return -1;
        }
        
        /* Map page with appropriate permissions */
        uint64_t page_flags = PTE_PRESENT | PTE_USER;
        if (flags & PTE_WRITE) {
            page_flags |= PTE_WRITE;
        }
        if (!(flags & PTE_NX)) {
            /* Executable - don't set NX bit */
        } else {
            page_flags |= PTE_NX;
        }
        
        int ret = process_map_page(proc, page_virt, phys_addr, page_flags);
        if (ret != 0) {
            serial_write("[PROC] ERROR: Failed to map segment page\r\n");
            pmm_free_page(phys_addr);
            return -1;
        }
    }
    
    /* TODO: Copy data from ELF file to mapped pages */
    /* This requires accessing physical memory through HHDM */
    /* For now, we just allocate and map the pages */
    
    serial_write("[PROC] Segment loaded successfully\r\n");
    
    return 0;
}

/**
 * Execute a process in user mode
 * This function switches the CPU from ring 0 (kernel) to ring 3 (user)
 * and jumps to the process entry point.
 *
 * IMPORTANT: This function does not return! It transfers control to user mode.
 */
void process_execute_user(process_t *proc) {
    if (proc == NULL) {
        serial_write("[PROC] ERROR: Cannot execute NULL process\r\n");
        return;
    }
    
    if (proc->regs.cr3 == 0) {
        serial_write("[PROC] ERROR: Process has no address space\r\n");
        return;
    }
    
    if (proc->regs.rip == 0) {
        serial_write("[PROC] ERROR: Process has no entry point\r\n");
        return;
    }
    
    serial_write("[PROC] Executing process in user mode...\r\n");
    
    extern process_t *current_process;
    current_process = proc;
    proc->state = PROCESS_RUNNING;
    
    /* Switch to process page tables */
    __asm__ volatile("mov %0, %%cr3" :: "r"(proc->regs.cr3) : "memory");
    
    /* Get user mode segment selectors from GDT */
    uint64_t user_data_seg = GDT_USER_DATA_SEL;  /* User data segment with RPL=3 */
    uint64_t user_code_seg = GDT_USER_CODE_SEL;  /* User code segment with RPL=3 */
    
    /* Jump to user mode using iretq */
    /* This will never return - we're switching to user mode permanently */
    enter_usermode(proc->regs.rip, proc->regs.rsp, user_data_seg, user_code_seg);
    
    /* Should never reach here */
    serial_write("[PROC] ERROR: Returned from user mode!\r\n");
    while(1) {
        __asm__ volatile("hlt");
    }
}

/* RTOS Features */

void kmutex_lock(kmutex_t *m) {
    while (__sync_lock_test_and_set(&m->locked, 1)) {
        __asm__ volatile("hlt"); // Yield CPU to next tick
    }
}

void kmutex_unlock(kmutex_t *m) {
    __sync_lock_release(&m->locked);
}

void kqueue_send(kqueue_t *q, int msg) {
    kmutex_lock(&q->lock);
    q->messages[q->tail] = msg;
    q->tail = (q->tail + 1) % 16;
    kmutex_unlock(&q->lock);
}

int kqueue_receive(kqueue_t *q) {
    while (1) {
        kmutex_lock(&q->lock);
        if (q->head != q->tail) {
            int msg = q->messages[q->head];
            q->head = (q->head + 1) % 16;
            kmutex_unlock(&q->lock);
            return msg;
        }
        kmutex_unlock(&q->lock);
        __asm__ volatile("hlt"); // Wait for message
    }
}

process_t *process_create_kthread(const char *name, void (*entry)(void)) {
    process_t *proc = process_create(name, entry);
    if (!proc) return NULL;
    
    // Set up iretq frame for timer_irq.asm
    uint64_t *stack = (uint64_t *)proc->kernel_stack;
    
    *(--stack) = 0x10;          // SS (Kernel Data)
    *(--stack) = proc->kernel_stack; // RSP
    *(--stack) = 0x202;         // RFLAGS (IF=1)
    *(--stack) = 0x08;          // CS (Kernel Code)
    *(--stack) = (uint64_t)entry; // RIP
    
    // 15 general purpose registers pushed by timer_irq.asm
    for(int i=0; i<15; i++) {
        *(--stack) = 0;
    }
    
    proc->kernel_stack = (uint64_t)stack;
    proc->regs.cr3 = pagetable_create(); // Give it a basic pagetable just in case
    return proc;
}
