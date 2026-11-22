/* Voder OS - Symmetric Multiprocessing */

#ifndef _SMP_H
#define _SMP_H

#include <stdint.h>

#define MAX_CPUS 64

struct limine_smp_info;

typedef struct cpu {
    struct cpu *self;          /* GS:0 — pointer to this structure */
    uint32_t id;
    uint32_t lapic_id;
    uint64_t apic_base;        /* HHDM address of this CPU's local APIC */
    volatile uint64_t ticks;   /* LAPIC timer ticks on this CPU */
    volatile uint32_t online;
    uint64_t idle_stack;
    void (*work)(void *);      /* IPI-dispatched kernel work function */
    void *work_arg;
    volatile uint32_t work_done;
    uint64_t work_result;
    uint64_t reserved[2];
} __attribute__((aligned(128))) cpu_t;

extern cpu_t cpus[MAX_CPUS];
extern uint64_t ap_stack_tops[MAX_CPUS];
extern uint32_t bsp_cpu_id;
extern uint32_t smp_cpu_count;

/* Called early on the BSP (before interrupts/GDT setup). */
void smp_early_init(void);

/* Bring up APs; must be called after IDT/GDT/PIT are initialized. */
void smp_init(uint64_t hhdm);

/* Per-CPU accessor via GS base. */
cpu_t *smp_current_cpu(void);
uint32_t smp_current_cpu_id(void);

/* LAPIC helpers */
void lapic_eoi(void);
void apic_timer_handler(void);
void smp_ipi_handler(void);

/* Run a kernel function on every AP and wait for completion (IPI based). */
typedef void (*smp_work_fn)(void *);
void smp_broadcast(smp_work_fn fn, void *arg);

/* AP entry points */
void ap_entry_trampoline(struct limine_smp_info *info);
void ap_main(struct limine_smp_info *info);

/* Shared IDT (installed by kernel_preemptive.c) */
void idt_load_shared(void);

#endif /* _SMP_H */
