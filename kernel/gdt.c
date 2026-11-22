/* Voder OS - Per-CPU GDT/TSS implementation */

#include "include/gdt.h"
#include "include/smp.h"
#include <stdint.h>
#include <stddef.h>

/* External functions */
extern void serial_write(const char *str);

typedef struct {
    gdt_entry_t entries[7];
    gdt_ptr_t ptr;
    tss_t tss;
    uint64_t kernel_stack;
} cpu_gdt_t;

static cpu_gdt_t gdt_states[MAX_CPUS];
static uint8_t bsp_tss_stack[16384] __attribute__((aligned(16)));

/* External assembly functions to load GDT/TSS */
extern void gdt_load(uint64_t gdt_ptr_addr);
extern void tss_load(uint16_t tss_selector);

static void gdt_set_entry(cpu_gdt_t *g, int index, uint32_t base, uint32_t limit,
                          uint8_t access, uint8_t granularity) {
    g->entries[index].base_low = base & 0xFFFF;
    g->entries[index].base_middle = (base >> 16) & 0xFF;
    g->entries[index].base_high = (base >> 24) & 0xFF;
    g->entries[index].limit_low = limit & 0xFFFF;
    g->entries[index].granularity = ((limit >> 16) & 0x0F) | (granularity & 0xF0);
    g->entries[index].access = access;
}

static void gdt_set_tss(cpu_gdt_t *g, int index, uint64_t base, uint32_t limit) {
    g->entries[index].limit_low = limit & 0xFFFF;
    g->entries[index].base_low = base & 0xFFFF;
    g->entries[index].base_middle = (base >> 16) & 0xFF;
    g->entries[index].base_high = (base >> 24) & 0xFF;
    g->entries[index].access = 0x89; /* Present, Ring 0, 64-bit TSS */
    g->entries[index].granularity = (limit >> 16) & 0x0F;
    *(uint64_t *)&g->entries[index + 1] = base >> 32;
}

void gdt_init_cpu(int cpu_id, uint64_t stack_top) {
    if (cpu_id < 0 || cpu_id >= MAX_CPUS) return;
    cpu_gdt_t *g = &gdt_states[cpu_id];

    /* Entry 0: null descriptor */
    gdt_set_entry(g, 0, 0, 0, 0, 0);

    /* Entry 1: kernel code (ring 0, 64-bit) */
    gdt_set_entry(g, 1, 0, 0xFFFFF,
                  GDT_ACCESS_PRESENT | GDT_ACCESS_RING0 | GDT_ACCESS_MEMORY |
                  GDT_ACCESS_EXECUTABLE | GDT_ACCESS_RW,
                  GDT_GRAN_4K | GDT_GRAN_64BIT);

    /* Entry 2: kernel data (ring 0) */
    gdt_set_entry(g, 2, 0, 0xFFFFF,
                  GDT_ACCESS_PRESENT | GDT_ACCESS_RING0 | GDT_ACCESS_MEMORY | GDT_ACCESS_RW,
                  GDT_GRAN_4K | GDT_GRAN_32BIT);

    /* Entry 3: user code (ring 3, 64-bit) */
    gdt_set_entry(g, 3, 0, 0xFFFFF,
                  GDT_ACCESS_PRESENT | GDT_ACCESS_RING3 | GDT_ACCESS_MEMORY |
                  GDT_ACCESS_EXECUTABLE | GDT_ACCESS_RW,
                  GDT_GRAN_4K | GDT_GRAN_64BIT);

    /* Entry 4: user data (ring 3) */
    gdt_set_entry(g, 4, 0, 0xFFFFF,
                  GDT_ACCESS_PRESENT | GDT_ACCESS_RING3 | GDT_ACCESS_MEMORY | GDT_ACCESS_RW,
                  GDT_GRAN_4K | GDT_GRAN_32BIT);

    /* Zero the two TSS descriptors, then fill them in. */
    for (int i = 5; i < 7; i++) {
        g->entries[i].limit_low = 0;
        g->entries[i].base_low = 0;
        g->entries[i].base_middle = 0;
        g->entries[i].access = 0;
        g->entries[i].granularity = 0;
        g->entries[i].base_high = 0;
    }

    uint8_t *tss_ptr = (uint8_t *)&g->tss;
    for (size_t i = 0; i < sizeof(tss_t); i++) tss_ptr[i] = 0;

    g->tss.iomap_base = sizeof(tss_t);
    g->tss.rsp0 = stack_top;
    g->kernel_stack = stack_top;
    gdt_set_tss(g, 5, (uint64_t)&g->tss, sizeof(tss_t) - 1);

    g->ptr.limit = sizeof(g->entries) - 1;
    g->ptr.base = (uint64_t)&g->entries;

    gdt_load((uint64_t)&g->ptr);
    tss_load(GDT_TSS);
}

void gdt_init(void) {
    serial_write("[GDT] Initializing GDT...\r\n");
    gdt_init_cpu(0, (uint64_t)&bsp_tss_stack[sizeof(bsp_tss_stack)]);
    serial_write("[GDT] GDT and TSS loaded\r\n");
}

void tss_init(void) {
    serial_write("[TSS] TSS initialized\r\n");
}

void tss_set_kernel_stack(uint64_t stack) {
    uint32_t cpu_id = smp_current_cpu_id();
    if (cpu_id < MAX_CPUS) {
        gdt_states[cpu_id].tss.rsp0 = stack;
        gdt_states[cpu_id].kernel_stack = stack;
    }
}
