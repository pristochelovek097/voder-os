/* Voder OS - Global Descriptor Table (GDT) */

#ifndef _GDT_H
#define _GDT_H

#include <stdint.h>

/* GDT Entry Structure */
typedef struct {
    uint16_t limit_low;      /* Limit bits 0-15 */
    uint16_t base_low;       /* Base bits 0-15 */
    uint8_t  base_middle;    /* Base bits 16-23 */
    uint8_t  access;         /* Access byte */
    uint8_t  granularity;    /* Granularity byte */
    uint8_t  base_high;      /* Base bits 24-31 */
} __attribute__((packed)) gdt_entry_t;

/* GDT Pointer Structure */
typedef struct {
    uint16_t limit;          /* Size of GDT - 1 */
    uint64_t base;           /* Address of GDT */
} __attribute__((packed)) gdt_ptr_t;

/* TSS (Task State Segment) Structure for x86-64 */
typedef struct {
    uint32_t reserved0;
    uint64_t rsp0;           /* Stack pointer for ring 0 */
    uint64_t rsp1;           /* Stack pointer for ring 1 */
    uint64_t rsp2;           /* Stack pointer for ring 2 */
    uint64_t reserved1;
    uint64_t ist1;           /* Interrupt Stack Table 1 */
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;     /* I/O Map Base Address */
} __attribute__((packed)) tss_t;

/* Access byte flags */
#define GDT_ACCESS_PRESENT    0x80  /* Present bit */
#define GDT_ACCESS_RING0      0x00  /* Ring 0 (kernel) */
#define GDT_ACCESS_RING3      0x60  /* Ring 3 (user) */
#define GDT_ACCESS_MEMORY     0x10  /* Descriptor type (1 = code/data, 0 = system) */
#define GDT_ACCESS_EXECUTABLE 0x08  /* Executable (code segment) */
#define GDT_ACCESS_RW         0x02  /* Readable (code) / Writable (data) */
#define GDT_ACCESS_ACCESSED   0x01  /* Accessed bit */

/* Granularity byte flags */
#define GDT_GRAN_4K           0x80  /* 4KB granularity */
#define GDT_GRAN_BYTE         0x00  /* Byte granularity */
#define GDT_GRAN_64BIT        0x20  /* 64-bit code segment */
#define GDT_GRAN_32BIT        0x40  /* 32-bit protected mode */

/* Segment selectors */
#define GDT_KERNEL_CODE  0x08  /* Kernel code segment (ring 0) */
#define GDT_KERNEL_DATA  0x10  /* Kernel data segment (ring 0) */
#define GDT_USER_CODE    0x18  /* User code segment (ring 3) */
#define GDT_USER_DATA    0x20  /* User data segment (ring 3) */
#define GDT_TSS          0x28  /* TSS segment */

/* Selector with RPL (Requested Privilege Level) */
#define GDT_USER_CODE_SEL (GDT_USER_CODE | 3)  /* User code with RPL=3 */
#define GDT_USER_DATA_SEL (GDT_USER_DATA | 3)  /* User data with RPL=3 */

/* Functions */
void gdt_init(void);
void gdt_init_cpu(int cpu_id, uint64_t stack_top);
void tss_init(void);
void tss_set_kernel_stack(uint64_t stack);

#endif /* _GDT_H */
