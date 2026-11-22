/* Voder OS - Page Table Management Implementation */

#include "include/pagetable.h"
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* External functions */
extern void serial_write(const char *str);
extern uint64_t pmm_alloc_page(void);
extern void pmm_free_page(uint64_t phys);

/* Higher Half Direct Map offset (from Limine) */
static uint64_t hhdm_offset = 0xFFFF800000000000;

/* Current kernel PML4 (will be read from CR3) */
static uint64_t kernel_pml4 = 0;

/**
 * Convert physical address to virtual address using HHDM
 */
static inline void *phys_to_virt(uint64_t phys) {
    return (void *)(phys + hhdm_offset);
}

/**
 * Convert virtual address to physical address (only for HHDM region)
 */
static inline uint64_t virt_to_phys(void *virt) {
    return (uint64_t)virt - hhdm_offset;
}

/**
 * Zero out a page
 */
static void zero_page(void *page) {
    volatile uint64_t *p = (volatile uint64_t *)page;
    for (int i = 0; i < 512; i++) {
        p[i] = 0;
    }
}

/**
 * Get page table entry at a specific level
 */
static pte_t *get_pte(uint64_t pml4_phys, uint64_t virt, int level, bool create) {
    page_table_t *table = (page_table_t *)phys_to_virt(pml4_phys);
    
    /* Walk through page table levels */
    for (int l = PT_LEVEL_PML4; l > level; l--) {
        int index;
        
        switch (l) {
            case PT_LEVEL_PML4:
                index = VADDR_PML4_INDEX(virt);
                break;
            case PT_LEVEL_PDPT:
                index = VADDR_PDPT_INDEX(virt);
                break;
            case PT_LEVEL_PD:
                index = VADDR_PD_INDEX(virt);
                break;
            default:
                return NULL;
        }
        
        pte_t *entry = &table->entries[index];
        
        /* If entry not present, create it if requested */
        if (!(*entry & PTE_PRESENT)) {
            if (!create) {
                return NULL;
            }
            
            /* Allocate new page table */
            uint64_t new_table_phys = pagetable_alloc_page();
            if (new_table_phys == 0) {
                serial_write("[PT] ERROR: Failed to allocate page table\r\n");
                return NULL;
            }
            
            /* Zero out new table */
            zero_page(phys_to_virt(new_table_phys));
            
            /* Set entry to point to new table */
            *entry = new_table_phys | PTE_PRESENT | PTE_WRITE | PTE_USER;
        }
        
        /* Move to next level */
        uint64_t next_table_phys = PTE_ADDR(*entry);
        table = (page_table_t *)phys_to_virt(next_table_phys);
    }
    
    /* Return pointer to final entry */
    int index;
    switch (level) {
        case PT_LEVEL_PDPT:
            index = VADDR_PDPT_INDEX(virt);
            break;
        case PT_LEVEL_PD:
            index = VADDR_PD_INDEX(virt);
            break;
        case PT_LEVEL_PT:
            index = VADDR_PT_INDEX(virt);
            break;
        default:
            return NULL;
    }
    
    return &table->entries[index];
}

/**
 * Initialize page table management
 */
void pagetable_init(uint64_t hhdm_offset_param) {
    serial_write("[PT] Initializing page table management\r\n");
    
    /* Set HHDM offset from bootloader */
    hhdm_offset = hhdm_offset_param;
    serial_write("[PT] HHDM offset received\r\n");
    
    /* Get current CR3 (kernel page table) */
    kernel_pml4 = pagetable_get_current();
    
    serial_write("[PT] Kernel PML4 obtained\r\n");
    
    serial_write("[PT] Page table management initialized\r\n");
}

/**
 * Create a new page table hierarchy for a process
 */
uint64_t pagetable_create(void) {
    serial_write("[PT] Creating new page table\r\n");
    
    /* Allocate PML4 table */
    serial_write("[PT] Allocating PML4...\r\n");
    uint64_t pml4_phys = pagetable_alloc_page();
    if (pml4_phys == 0) {
        serial_write("[PT] ERROR: Failed to allocate PML4\r\n");
        return 0;
    }
    serial_write("[PT] PML4 allocated\r\n");
    
    /* Zero out PML4 */
    serial_write("[PT] Zeroing PML4...\r\n");
    page_table_t *pml4 = (page_table_t *)phys_to_virt(pml4_phys);
    serial_write("[PT] Calling zero_page...\r\n");
    zero_page(pml4);
    serial_write("[PT] PML4 zeroed\r\n");
    
    /* Clone kernel mappings (higher half) */
    serial_write("[PT] Cloning kernel mappings...\r\n");
    pagetable_clone_kernel(pml4_phys);
    
    serial_write("[PT] Page table created successfully\r\n");
    
    return pml4_phys;
}

/**
 * Destroy a page table hierarchy
 */
void pagetable_destroy(uint64_t pml4_phys) {
    serial_write("[PT] Destroying page table\r\n");
    
    page_table_t *pml4 = (page_table_t *)phys_to_virt(pml4_phys);
    
    /* Free all user space page tables (lower half, entries 0-255) */
    for (int i = 0; i < 256; i++) {
        if (pml4->entries[i] & PTE_PRESENT) {
            uint64_t pdpt_phys = PTE_ADDR(pml4->entries[i]);
            page_table_t *pdpt = (page_table_t *)phys_to_virt(pdpt_phys);
            
            /* Free PD tables */
            for (int j = 0; j < 512; j++) {
                if (pdpt->entries[j] & PTE_PRESENT) {
                    uint64_t pd_phys = PTE_ADDR(pdpt->entries[j]);
                    page_table_t *pd = (page_table_t *)phys_to_virt(pd_phys);
                    
                    /* Free PT tables */
                    for (int k = 0; k < 512; k++) {
                        if (pd->entries[k] & PTE_PRESENT) {
                            uint64_t pt_phys = PTE_ADDR(pd->entries[k]);
                            pagetable_free_page(pt_phys);
                        }
                    }
                    
                    pagetable_free_page(pd_phys);
                }
            }
            
            pagetable_free_page(pdpt_phys);
        }
    }
    
    /* Free PML4 itself */
    pagetable_free_page(pml4_phys);
    
    serial_write("[PT] Page table destroyed\r\n");
}

/**
 * Destroy a page table hierarchy AND free all user data pages mapped in it
 * (ELF segments, user stack). Walk only the lower half (userspace, entries
 * 0-255) — the upper half is shared kernel mappings, touching it would be
 * fatal. Suitable for calling from the scheduler when releasing a zombie.
 */
void pagetable_destroy_full(uint64_t pml4_phys) {
    if (pml4_phys == 0) return;

    page_table_t *pml4 = (page_table_t *)phys_to_virt(pml4_phys);

    for (int i = 0; i < 256; i++) {
        if (!(pml4->entries[i] & PTE_PRESENT)) continue;

        uint64_t pdpt_phys = PTE_ADDR(pml4->entries[i]);
        page_table_t *pdpt = (page_table_t *)phys_to_virt(pdpt_phys);

        for (int j = 0; j < 512; j++) {
            if (!(pdpt->entries[j] & PTE_PRESENT)) continue;

            uint64_t pd_phys = PTE_ADDR(pdpt->entries[j]);
            page_table_t *pd = (page_table_t *)phys_to_virt(pd_phys);

            for (int k = 0; k < 512; k++) {
                if (!(pd->entries[k] & PTE_PRESENT)) continue;

                uint64_t pt_phys = PTE_ADDR(pd->entries[k]);
                page_table_t *pt = (page_table_t *)phys_to_virt(pt_phys);

                /* Leaf pages: data (ELF, user stack) — freeing them is the
                   whole point; the old pagetable_destroy leaked them. */
                for (int m = 0; m < 512; m++) {
                    if (pt->entries[m] & PTE_PRESENT) {
                        pmm_free_page(PTE_ADDR(pt->entries[m]));
                    }
                }

                pagetable_free_page(pt_phys);
            }

            pagetable_free_page(pd_phys);
        }

        pagetable_free_page(pdpt_phys);
    }

    pagetable_free_page(pml4_phys);
}

/**
 * Map a virtual address to a physical address
 */
int pagetable_map(uint64_t pml4_phys, uint64_t virt, uint64_t phys, uint64_t flags) {
    /* Get or create page table entry */
    pte_t *pte = get_pte(pml4_phys, virt, PT_LEVEL_PT, true);
    if (pte == NULL) {
        serial_write("[PT] ERROR: Failed to get PTE\r\n");
        return -1;
    }
    
    /* Check if already mapped */
    if (*pte & PTE_PRESENT) {
        serial_write("[PT] WARNING: Page already mapped\r\n");
    }
    
    /* Set page table entry */
    *pte = (phys & 0x000FFFFFFFFFF000ULL) | flags | PTE_PRESENT;
    
    /* Flush TLB for this address */
    __asm__ volatile("invlpg (%0)" : : "r"(virt) : "memory");
    
    return 0;
}

/**
 * Unmap a virtual address
 */
void pagetable_unmap(uint64_t pml4_phys, uint64_t virt) {
    /* Get page table entry */
    pte_t *pte = get_pte(pml4_phys, virt, PT_LEVEL_PT, false);
    if (pte == NULL || !(*pte & PTE_PRESENT)) {
        return;  /* Not mapped */
    }
    
    /* Clear entry */
    *pte = 0;
    
    /* Flush TLB */
    __asm__ volatile("invlpg (%0)" : : "r"(virt) : "memory");
}

/**
 * Get physical address for a virtual address
 */
uint64_t pagetable_virt_to_phys(uint64_t pml4_phys, uint64_t virt) {
    /* Get page table entry */
    pte_t *pte = get_pte(pml4_phys, virt, PT_LEVEL_PT, false);
    if (pte == NULL || !(*pte & PTE_PRESENT)) {
        return 0;  /* Not mapped */
    }
    
    /* Extract physical address and add offset */
    uint64_t phys = PTE_ADDR(*pte);
    uint64_t offset = virt & VADDR_OFFSET_MASK;
    
    return phys + offset;
}

/**
 * Switch to a different page table
 */
void pagetable_switch(uint64_t pml4_phys) {
    __asm__ volatile("mov %0, %%cr3" : : "r"(pml4_phys) : "memory");
}

/**
 * Get current page table (CR3 value)
 */
uint64_t pagetable_get_current(void) {
    uint64_t cr3;
    __asm__ volatile("mov %%cr3, %0" : "=r"(cr3));
    return cr3 & 0x000FFFFFFFFFF000ULL;  /* Mask off flags */
}

/**
 * Clone kernel mappings into a process page table
 *
 * NOTE: For now, we skip cloning kernel mappings because accessing kernel_pml4
 * through HHDM causes triple faults. The kernel will remain mapped through
 * Limine's page tables. In a production OS, you'd properly clone the kernel
 * mappings or use recursive page tables.
 */
void pagetable_clone_kernel(uint64_t pml4_phys) {
    serial_write("[PT] pagetable_clone_kernel() called\r\n");
    
    /* Get virtual addresses of both PML4s */
    volatile uint64_t *new_pml4 = (volatile uint64_t *)phys_to_virt(pml4_phys);
    volatile uint64_t *kern_pml4 = (volatile uint64_t *)phys_to_virt(kernel_pml4);
    
    serial_write("[PT] Copying upper half (kernel) entries...\r\n");
    
    /* Copy upper half of PML4 (entries 256-511) from kernel to new PML4
     * This maps the kernel space (0xFFFF800000000000 and above)
     * Use volatile pointers to prevent compiler optimization issues */
    for (int i = 256; i < 512; i++) {
        new_pml4[i] = kern_pml4[i];
    }
    
    serial_write("[PT] Kernel mappings cloned successfully\r\n");
}

/**
 * Allocate a physical page
 */
uint64_t pagetable_alloc_page(void) {
    return pmm_alloc_page();
}

/**
 * Free a physical page
 */
void pagetable_free_page(uint64_t phys) {
    pmm_free_page(phys);
}
