/* Voder OS - SMP bring-up using the Limine SMP protocol.
 *
 * Limine starts all APs in long mode before handing control to the kernel.
 * We point each AP's goto_address at ap_entry_trampoline, give it a per-CPU
 * GDT/TSS and a private stack, then let it idle with a local APIC timer. The
 * global process scheduler stays on the BSP: the rest of the kernel (VFS,
 * framebuffer, PMM, syscall paths) is not yet per-CPU reentrant, so APs do
 * not race it. The SMP groundwork (GS, APIC, per-CPU state) is in place for
 * future work-distribution.
 */

#include "include/smp.h"
#include "include/cpu.h"
#include "include/gdt.h"
#include "include/limine.h"
#include <stdint.h>
#include <stddef.h>

extern void serial_write(const char *str);

/* SMP request. Disabled by default until it is proven on real BIOS hardware:
   Limine starts APs before handing control to us, and a failing AP can reset
   the whole machine before our kernel ever runs. Set VODER_ENABLE_SMP=1 to
   build with SMP again. */
#ifndef VODER_ENABLE_SMP
#define VODER_ENABLE_SMP 0
#endif
#ifndef VODER_SMP_MINIMAL
#define VODER_SMP_MINIMAL 0
#endif

#if VODER_ENABLE_SMP
__attribute__((used, section(".requests")))
static volatile struct limine_smp_request smp_request = {
    .id = LIMINE_SMP_REQUEST,
    .revision = 0,
    .flags = 0
};
#endif

cpu_t cpus[MAX_CPUS] __attribute__((aligned(128)));
uint64_t ap_stack_tops[MAX_CPUS];
static uint8_t ap_stacks[MAX_CPUS][16384] __attribute__((aligned(16)));

uint32_t bsp_cpu_id = 0;
uint32_t smp_cpu_count = 1;
static uint64_t smp_hhdm = 0xFFFF800000000000ULL;
static uint32_t bsp_lapic_id = 0;
static void smp_selftest_work(void *arg);

/* LAPIC register offsets */
#define LAPIC_TPR        0x080
#define LAPIC_EOI        0x0B0
#define LAPIC_LVT_TIMER  0x320
#define LAPIC_TIMER_INIT 0x380
#define LAPIC_TIMER_DIV  0x3E0
#define LAPIC_ICR_LOW    0x300
#define LAPIC_ICR_HIGH   0x310
#define LAPIC_SVR        0x0F0

#define LAPIC_TIMER_VECTOR 0x30
#define LAPIC_TIMER_PERIODIC (1u << 17) /* LVT bits 18:17 = 01b */

static inline uint64_t read_msr(uint32_t msr) {
    uint32_t lo, hi;
    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((uint64_t)hi << 32) | lo;
}

static inline void write_msr(uint32_t msr, uint64_t value) {
    __asm__ volatile("wrmsr" : : "c"(msr), "a"((uint32_t)value),
                     "d"((uint32_t)(value >> 32)));
}

static inline void set_gs_base(void *ptr) {
    write_msr(0xC0000101u /* MSR_GS_BASE */, (uint64_t)ptr);
}

static inline uint32_t lapic_read(volatile cpu_t *c, uint32_t reg) {
    if (c->apic_base == 0) return 0;
    return *(volatile uint32_t *)(c->apic_base + reg);
}

static inline void lapic_write(volatile cpu_t *c, uint32_t reg, uint32_t value) {
    if (c->apic_base == 0) return;
    *(volatile uint32_t *)(c->apic_base + reg) = value;
}

cpu_t *smp_current_cpu(void) {
    /* Read the local APIC ID instead of dereferencing GS. GS base can be
       clobbered by segment reloads on some CPUs, and the APIC ID is always
       authoritative. This path is only used by AP timer ticks and TSS setup. */
    uint64_t msr = read_msr(0x1Bu);
    uint64_t base = (msr & 0xFFFFFFFFFFFFF000ULL) + smp_hhdm;
    uint32_t lapic_id = *(volatile uint32_t *)(base + 0x20) >> 24;

    if (lapic_id == bsp_lapic_id) return &cpus[0];

    for (uint32_t i = 1; i < MAX_CPUS; i++) {
        if (cpus[i].lapic_id == lapic_id) return &cpus[i];
    }
    return &cpus[0];
}

uint32_t smp_current_cpu_id(void) {
    cpu_t *c = smp_current_cpu();
    return c ? c->id : 0;
}

void lapic_eoi(void) {
    cpu_t *c = smp_current_cpu();
    if (c) lapic_write(c, LAPIC_EOI, 0);
}

static void lapic_probe(cpu_t *c) {
    uint64_t base = read_msr(0x1Bu /* MSR_APIC_BASE */);
    /* Enable the local APIC if firmware left it disabled. */
    if (!(base & (1ULL << 11))) {
        base |= (1ULL << 11);
        write_msr(0x1Bu, base);
    }
    c->apic_base = (base & 0xFFFFFFFFFFFFF000ULL) + smp_hhdm;
    lapic_write(c, LAPIC_SVR, 0x1FF); /* enabled, spurious vector 0xFF */
}

void smp_early_init(void) {
    bsp_cpu_id = 0;
    cpus[0].self = &cpus[0];
    cpus[0].id = 0;
    cpus[0].online = 1;
    set_gs_base(&cpus[0]);
}

void smp_init(uint64_t hhdm) {
    smp_hhdm = hhdm;
    smp_early_init();

    /* Private kernel stacks for secondary CPUs. */
    for (uint32_t i = 0; i < MAX_CPUS; i++) {
        ap_stack_tops[i] = (uint64_t)&ap_stacks[i][sizeof(ap_stacks[i])];
    }

    serial_write("[SMP] Initializing symmetric multiprocessing\r\n");

#if VODER_ENABLE_SMP
    struct limine_smp_response *resp =
        smp_request.response ? smp_request.response : NULL;
#else
    struct limine_smp_response *resp = NULL;
#endif

    if (resp == NULL || resp->cpu_count == 0) {
        serial_write("[SMP] No SMP response, running single-core\r\n");
        return;
    }

    bsp_lapic_id = resp->bsp_lapic_id;
#if VODER_ENABLE_SMP && !VODER_SMP_MINIMAL
    cpus[0].lapic_id = bsp_lapic_id;
    lapic_probe(&cpus[0]);
#endif

    uint32_t ap_idx = 1;
    uint64_t count = resp->cpu_count;
    if (count > MAX_CPUS) count = MAX_CPUS;

    /* Register all APs. The BSP is always CPU 0 regardless of its position
       in the bootloader's list. */
    for (uint64_t i = 0; i < count; i++) {
        struct limine_smp_info *info = resp->cpus[i];
        if (info == NULL) continue;

        if (info->lapic_id == bsp_lapic_id) {
            info->extra_argument = 0;
            continue;
        }
        if (ap_idx >= MAX_CPUS) break;

        cpus[ap_idx].self = &cpus[ap_idx];
        cpus[ap_idx].id = ap_idx;
        cpus[ap_idx].lapic_id = info->lapic_id;
        cpus[ap_idx].idle_stack = ap_stack_tops[ap_idx];
        info->extra_argument = ap_idx;
        info->goto_address = ap_entry_trampoline;
        ap_idx++;
    }

    smp_cpu_count = ap_idx;


    /* Wait until every AP has reached its idle loop. */
    uint32_t online = 1;
    for (volatile uint64_t spin = 0;
         spin < 200000000ULL && online < smp_cpu_count; spin++) {
        online = 0;
        for (uint32_t i = 0; i < smp_cpu_count; i++) {
            online += cpus[i].online ? 1 : 0;
        }
        __asm__ volatile("pause");
    }

    char msg[32];
    int n = 0;
    const char *label = "[SMP] CPUs online: ";
    while (*label) msg[n++] = *label++;
    msg[n++] = (char)('0' + (smp_cpu_count / 10) % 10);
    msg[n++] = (char)('0' + smp_cpu_count % 10);
    msg[n++] = '\n';
    msg[n] = '\0';
    serial_write(msg);

#if !VODER_SMP_MINIMAL
    /* Prove the APs are real execution contexts, not just "online" flags. */
    smp_broadcast(smp_selftest_work, NULL);
#endif
}

void apic_timer_handler(void) {
    cpu_t *c = smp_current_cpu();
    if (c) c->ticks++;
    lapic_eoi();
}

void smp_ipi_handler(void) {
    cpu_t *c = smp_current_cpu();
    if (c && c->work) {
        c->work(c->work_arg);
        c->work_done = 1;
        c->work = NULL;
    }
    lapic_eoi();
}

static void smp_send_ipi(volatile cpu_t *target, uint8_t vector) {
    volatile cpu_t *bsp = &cpus[0];
    /* Wait for a previous ICR write to finish. */
    for (int i = 0; i < 100000 && (lapic_read(bsp, LAPIC_ICR_LOW) & (1u << 12)); i++) {
        __asm__ volatile("pause");
    }
    lapic_write(bsp, LAPIC_ICR_HIGH, target->lapic_id << 24);
    lapic_write(bsp, LAPIC_ICR_LOW, vector);
}

void smp_broadcast(smp_work_fn fn, void *arg) {
    if (fn == NULL || smp_cpu_count < 2) return;

    for (uint32_t i = 1; i < smp_cpu_count; i++) {
        cpus[i].work = fn;
        cpus[i].work_arg = arg;
        cpus[i].work_done = 0;
    }
    for (uint32_t i = 1; i < smp_cpu_count; i++) {
        smp_send_ipi(&cpus[i], 0x31);
    }

    for (volatile uint64_t spin = 0; spin < 500000000ULL; spin++) {
        uint32_t done = 0;
        for (uint32_t i = 1; i < smp_cpu_count; i++) {
            done += cpus[i].work_done ? 1 : 0;
        }
        if (done == smp_cpu_count - 1) return;
        __asm__ volatile("pause");
    }
    serial_write("[SMP] WARNING: IPI work timed out\r\n");
}

/* Tiny compute kernel used to prove APs really execute code in parallel. */
static void smp_selftest_work(void *arg) {
    (void)arg;
    uint64_t sum = 0;
    for (uint64_t i = 1; i <= 200000; i++) {
        sum = (sum + i * i) % 1000000007ULL;
    }
    cpu_t *c = smp_current_cpu();
    if (c) c->work_result = sum;
}

void ap_main(struct limine_smp_info *info) {
    uint32_t idx = (uint32_t)info->extra_argument;
    cpu_t *c = &cpus[idx];

    c->self = c;
    c->id = idx;
    c->lapic_id = info->lapic_id;
    c->idle_stack = ap_stack_tops[idx];

#if VODER_SMP_MINIMAL
    /* Conservative mode: do the absolute minimum on an AP. Limine has already
       put it in long mode with valid kernel page tables; we simply park it.
       No LAPIC MMIO, no IPI, no GDT/TSS reload, no serial output. */
    c->online = 1;
    __asm__ volatile("cli");
    for (;;) {
        __asm__ volatile("hlt");
    }
#else
    cpu_init_ap();

    /* Per-CPU GDT/TSS with a private ring-0 stack. */
    gdt_init_cpu(idx, ap_stack_tops[idx]);
    set_gs_base(c);
    idt_load_shared();

    /* Local APIC timer: periodic ~6 ms tick, vector 0x30. */
    lapic_probe(c);
    lapic_write(c, LAPIC_TPR, 0);
    lapic_write(c, LAPIC_TIMER_DIV, 0x3); /* divide by 16 */
    lapic_write(c, LAPIC_LVT_TIMER, LAPIC_TIMER_VECTOR | LAPIC_TIMER_PERIODIC);
    lapic_write(c, LAPIC_TIMER_INIT, 1000000);

    c->online = 1;

    char msg[32];
    int n = 0;
    const char *label = "[SMP] AP online: ";
    while (*label) msg[n++] = *label++;
    msg[n++] = (char)('0' + idx / 10);
    msg[n++] = (char)('0' + idx % 10);
    msg[n++] = '\n';
    msg[n] = '\0';
    serial_write(msg);

    __asm__ volatile("sti");
    for (;;) {
        __asm__ volatile("hlt");
    }
#endif
}
