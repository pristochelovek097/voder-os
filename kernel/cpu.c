/* Voder OS - CPU features, NX/DEP enablement and ASLR entropy */

#include "include/cpu.h"
#include <stdint.h>
#include <stdbool.h>

extern void serial_write(const char *str);

bool cpu_has_nx = false;
bool cpu_has_rdrand = false;
bool cpu_has_smep = false;

static uint64_t rng_state = 0;

static inline void cpuid(uint32_t leaf, uint32_t subleaf,
                         uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
    __asm__ volatile("cpuid"
                     : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d)
                     : "a"(leaf), "c"(subleaf));
}

static inline uint64_t read_msr(uint32_t msr) {
    uint32_t lo, hi;
    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((uint64_t)hi << 32) | lo;
}

static inline void write_msr(uint32_t msr, uint64_t value) {
    __asm__ volatile("wrmsr" : : "c"(msr), "a"((uint32_t)value),
                     "d"((uint32_t)(value >> 32)));
}

static inline uint64_t read_tsc(void) {
    uint32_t lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

#define MSR_EFER 0xC0000080u
#define EFER_NXE (1ULL << 11)

static void serial_hex(const char *label, uint64_t value) {
    static const char hex[] = "0123456789ABCDEF";
    char buf[19];
    serial_write(label);
    serial_write("0x");
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 0; i < 16; i++) {
        buf[2 + i] = hex[(value >> (60 - i * 4)) & 0xF];
    }
    buf[18] = '\0';
    serial_write(buf + 2);
    serial_write("\r\n");
}

void cpu_init_early(void) {
    uint32_t a, b, c, d;

    /* NX: CPUID.80000001H:EDX[20] */
    cpuid(0x80000000u, 0, &a, &b, &c, &d);
    if (a >= 0x80000001u) {
        cpuid(0x80000001u, 0, &a, &b, &c, &d);
        cpu_has_nx = (d & (1u << 20)) != 0;
    }

    /* RDRAND: CPUID.01H:ECX[30], SMEP: CPUID.07H:EBX[7] */
    cpuid(0, 0, &a, &b, &c, &d);
    uint32_t max_leaf = a;
    if (max_leaf >= 1) {
        cpuid(1, 0, &a, &b, &c, &d);
        cpu_has_rdrand = (c & (1u << 30)) != 0;
    }
    if (max_leaf >= 7) {
        cpuid(7, 0, &a, &b, &c, &d);
        cpu_has_smep = (b & (1u << 7)) != 0;
    }

    /* Enable EFER.NXE before any NX PTE is consumed. */
    if (cpu_has_nx) {
        uint64_t efer = read_msr(MSR_EFER);
        if (!(efer & EFER_NXE)) {
            efer |= EFER_NXE;
            write_msr(MSR_EFER, efer);
        }
    }

    /* CR0: clear EM/TS, enable MP and WP (kernel must respect RO pages). */
    uint64_t cr0;
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 &= ~((1ULL << 2) | (1ULL << 3)); /* EM, TS */
    cr0 |= (1ULL << 1) | (1ULL << 16);   /* MP, WP */
    __asm__ volatile("mov %0, %%cr0" :: "r"(cr0));

    /* CR4: OSFXSR/OSXMMEXCPT for SSE, SMEP when available. */
    uint64_t cr4;
    __asm__ volatile("mov %%cr4, %0" : "=r"(cr4));
    cr4 |= (1ULL << 9) | (1ULL << 10);
    if (cpu_has_smep) {
        cr4 |= (1ULL << 20);
    }
    __asm__ volatile("mov %0, %%cr4" :: "r"(cr4));

    serial_write("[CPU] NX/DEP: ");
    serial_write(cpu_has_nx ? "enabled" : "NOT SUPPORTED");
    serial_write(", SMEP: ");
    serial_write(cpu_has_smep ? "enabled" : "not supported");
    serial_write(", RDRAND: ");
    serial_write(cpu_has_rdrand ? "yes" : "no");
    serial_write("\r\n");

    serial_hex("[CPU] EFER: ", read_msr(MSR_EFER));
}

void cpu_init_ap(void) {
    if (cpu_has_nx) {
        uint64_t efer = read_msr(MSR_EFER);
        write_msr(MSR_EFER, efer | EFER_NXE);
    }

    uint64_t cr0;
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 &= ~((1ULL << 2) | (1ULL << 3));
    cr0 |= (1ULL << 1) | (1ULL << 16); /* MP, WP */
    __asm__ volatile("mov %0, %%cr0" :: "r"(cr0));

    uint64_t cr4;
    __asm__ volatile("mov %%cr4, %0" : "=r"(cr4));
    cr4 |= (1ULL << 9) | (1ULL << 10);
    if (cpu_has_smep) cr4 |= (1ULL << 20);
    __asm__ volatile("mov %0, %%cr4" :: "r"(cr4));
}

void random_init(void) {
    rng_state = read_tsc() ^ 0x9E3779B97F4A7C15ULL;
    uint64_t x = 0;
    if (cpu_has_rdrand) {
        for (int i = 0; i < 8; i++) {
            unsigned char ok;
            __asm__ volatile("rdrand %0; setc %1" : "=r"(x), "=qm"(ok));
            if (ok) rng_state ^= x << (i * 8);
        }
    }
    /* Mix with the current stack address as a little extra boot entropy. */
    uint64_t sp;
    __asm__ volatile("mov %%rsp, %0" : "=r"(sp));
    rng_state ^= sp * 0x2545F4914F6CDD1DULL;
    if (rng_state == 0) rng_state = 0x123456789ABCDEFULL;
}

uint64_t random_u64(void) {
    if (cpu_has_rdrand) {
        for (int i = 0; i < 16; i++) {
            uint64_t v;
            unsigned char ok;
            __asm__ volatile("rdrand %0; setc %1" : "=r"(v), "=qm"(ok));
            if (ok) return v;
        }
    }
    /* xorshift64* fallback */
    uint64_t x = rng_state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng_state = x;
    return x * 0x2545F4914F6CDD1DULL;
}

uint64_t random_range(uint64_t max) {
    if (max == 0) return 0;
    return random_u64() % max;
}
