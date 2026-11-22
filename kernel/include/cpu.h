/* Voder OS - CPU feature detection and hardening setup */

#ifndef _CPU_H
#define _CPU_H

#include <stdint.h>
#include <stdbool.h>

extern bool cpu_has_nx;
extern bool cpu_has_rdrand;
extern bool cpu_has_smep;

/* Detect CPU features and enable NX/SSE/WP/SMEP early in boot. */
void cpu_init_early(void);

/* Same protection setup on secondary CPUs (no detection/printing). */
void cpu_init_ap(void);

/* 64-bit entropy for ASLR (RDRAND when available, otherwise TSC xorshift). */
void random_init(void);
uint64_t random_u64(void);
uint64_t random_range(uint64_t max); /* [0, max) */

#endif /* _CPU_H */
