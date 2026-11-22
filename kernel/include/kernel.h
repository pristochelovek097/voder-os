/* Voder OS Kernel Header */

#ifndef _KERNEL_H
#define _KERNEL_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* Kernel version */
#define VODER_VERSION_MAJOR 0
#define VODER_VERSION_MINOR 1
#define VODER_VERSION_PATCH 0

/* Memory management */
#define PAGE_SIZE 4096
#define KERNEL_VIRTUAL_BASE 0xFFFFFFFF80000000

/* Terminal colors */
#define VGA_COLOR_BLACK 0
#define VGA_COLOR_BLUE 1
#define VGA_COLOR_GREEN 2
#define VGA_COLOR_CYAN 3
#define VGA_COLOR_RED 4
#define VGA_COLOR_MAGENTA 5
#define VGA_COLOR_BROWN 6
#define VGA_COLOR_LIGHT_GREY 7
#define VGA_COLOR_DARK_GREY 8
#define VGA_COLOR_LIGHT_BLUE 9
#define VGA_COLOR_LIGHT_GREEN 10
#define VGA_COLOR_LIGHT_CYAN 11
#define VGA_COLOR_LIGHT_RED 12
#define VGA_COLOR_LIGHT_MAGENTA 13
#define VGA_COLOR_LIGHT_BROWN 14
#define VGA_COLOR_WHITE 15

/* Function declarations */

/* Terminal */
void terminal_set_hhdm(uint64_t offset);
void terminal_init(void);
void terminal_putchar(char c);
void terminal_write(const char *data, size_t size);
void terminal_writestring(const char *data);
void terminal_setcolor(uint8_t color);

/* Memory */
void pmm_init(void *memmap, size_t entry_count);
void *pmm_alloc(void);
void pmm_free(void *page);
void vmm_init(void);
void *kmalloc(size_t size);
void kfree(void *ptr);

/* Interrupts */
void idt_init(void);
void pic_init(void);

/* Utilities */
void kernel_panic(const char *message);

/* Test processes */
void test_process_1(void);
void test_process_2(void);
void test_process_3(void);

#ifdef __cplusplus
extern "C" {
#endif

void kernel_main(void);

#ifdef __cplusplus
}
#endif

#endif /* _KERNEL_H */
