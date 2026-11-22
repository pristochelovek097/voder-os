/* Voder OS - Page Table Management */

#ifndef _PAGETABLE_H
#define _PAGETABLE_H

#include <stdint.h>
#include <stdbool.h>

/* Page size */
#define PAGE_SIZE 4096

/* Page table entry flags */
#define PTE_PRESENT    (1ULL << 0)   /* Page is present in memory */
#define PTE_WRITE      (1ULL << 1)   /* Page is writable */
#define PTE_USER       (1ULL << 2)   /* Page is accessible from user mode */
#define PTE_WRITETHROUGH (1ULL << 3) /* Write-through caching */
#define PTE_NOCACHE    (1ULL << 4)   /* Disable caching */
#define PTE_ACCESSED   (1ULL << 5)   /* Page has been accessed */
#define PTE_DIRTY      (1ULL << 6)   /* Page has been written to */
#define PTE_HUGE       (1ULL << 7)   /* Huge page (2MB or 1GB) */
#define PTE_GLOBAL     (1ULL << 8)   /* Global page (not flushed on CR3 reload) */
#define PTE_NX         (1ULL << 63)  /* No execute */

/* Page table levels in x86-64 4-level paging */
#define PT_LEVEL_PML4  3  /* Page Map Level 4 */
#define PT_LEVEL_PDPT  2  /* Page Directory Pointer Table */
#define PT_LEVEL_PD    1  /* Page Directory */
#define PT_LEVEL_PT    0  /* Page Table */

/* Virtual address breakdown */
#define VADDR_PML4_SHIFT 39
#define VADDR_PDPT_SHIFT 30
#define VADDR_PD_SHIFT   21
#define VADDR_PT_SHIFT   12
#define VADDR_OFFSET_MASK 0xFFF

#define VADDR_PML4_INDEX(addr) (((addr) >> VADDR_PML4_SHIFT) & 0x1FF)
#define VADDR_PDPT_INDEX(addr) (((addr) >> VADDR_PDPT_SHIFT) & 0x1FF)
#define VADDR_PD_INDEX(addr)   (((addr) >> VADDR_PD_SHIFT) & 0x1FF)
#define VADDR_PT_INDEX(addr)   (((addr) >> VADDR_PT_SHIFT) & 0x1FF)

/* Extract physical address from PTE */
#define PTE_ADDR(pte) ((pte) & 0x000FFFFFFFFFF000ULL)

/* Page table entry type */
typedef uint64_t pte_t;

/* Page table structure (512 entries per table) */
typedef struct {
    pte_t entries[512];
} __attribute__((aligned(PAGE_SIZE))) page_table_t;

/**
 * Initialize page table management
 * @param hhdm_offset Higher Half Direct Map offset from bootloader
 */
void pagetable_init(uint64_t hhdm_offset);

/**
 * Create a new page table hierarchy for a process
 * Returns physical address of PML4 table
 */
uint64_t pagetable_create(void);

/**
 * Destroy a page table hierarchy
 */
void pagetable_destroy(uint64_t pml4_phys);

/**
 * Destroy page table hierarchy AND free all user data pages (ELF, stack)
 * Only walks the userspace half (PML4 entries 0..255)
 */
void pagetable_destroy_full(uint64_t pml4_phys);

/**
 * Map a virtual address to a physical address
 * 
 * @param pml4_phys Physical address of PML4 table
 * @param virt Virtual address to map
 * @param phys Physical address to map to
 * @param flags Page flags (PTE_PRESENT, PTE_WRITE, PTE_USER, etc.)
 * @return 0 on success, -1 on error
 */
int pagetable_map(uint64_t pml4_phys, uint64_t virt, uint64_t phys, uint64_t flags);

/**
 * Unmap a virtual address
 * 
 * @param pml4_phys Physical address of PML4 table
 * @param virt Virtual address to unmap
 */
void pagetable_unmap(uint64_t pml4_phys, uint64_t virt);

/**
 * Get physical address for a virtual address
 * 
 * @param pml4_phys Physical address of PML4 table
 * @param virt Virtual address to translate
 * @return Physical address, or 0 if not mapped
 */
uint64_t pagetable_virt_to_phys(uint64_t pml4_phys, uint64_t virt);

/**
 * Switch to a different page table
 * 
 * @param pml4_phys Physical address of PML4 table
 */
void pagetable_switch(uint64_t pml4_phys);

/**
 * Get current page table (CR3 value)
 * 
 * @return Physical address of current PML4 table
 */
uint64_t pagetable_get_current(void);

/**
 * Clone kernel mappings into a process page table
 * This maps the higher half kernel space into the process
 * 
 * @param pml4_phys Physical address of process PML4 table
 */
void pagetable_clone_kernel(uint64_t pml4_phys);

/**
 * Allocate a physical page
 * Returns physical address of allocated page
 */
uint64_t pagetable_alloc_page(void);

/**
 * Free a physical page
 */
void pagetable_free_page(uint64_t phys);

#endif /* _PAGETABLE_H */
