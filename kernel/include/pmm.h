/* Voder OS - Physical Memory Manager */

#ifndef _PMM_H
#define _PMM_H

#include <stdint.h>
#include <stdbool.h>

/**
 * Initialize physical memory manager from the Limine memory map.
 *
 * @param hhdm Higher Half Direct Map offset
 */
void pmm_init(uint64_t hhdm);

/**
 * Allocate a physical page (4KB)
 * 
 * @return Physical address of allocated page, or 0 on failure
 */
uint64_t pmm_alloc_page(void);

/**
 * Free a physical page
 * 
 * @param phys Physical address of page to free
 */
void pmm_free_page(uint64_t phys);

/**
 * Get total available memory in bytes
 */
uint64_t pmm_get_total_memory(void);

/* Get free memory in bytes */
uint64_t pmm_get_free_memory(void);

/**
 * Get used memory in bytes
 */
uint64_t pmm_get_used_memory(void);

#endif /* _PMM_H */
