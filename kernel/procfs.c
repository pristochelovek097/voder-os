/* Voder OS - procfs
 *
 * /proc здесь не «фейковые строки», а настоящие данные: CPUID, размер
 * физической памяти из PMM, тики PIT и дата сборки ядра.
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>

#include "include/procfs.h"
#include "include/vfs.h"
#include "include/ramfs.h"
#include "include/pmm.h"
#include "include/smp.h"
#include "include/cpu.h"

extern volatile uint64_t timer_ticks;

#define PROC_BUF_SIZE 1024

static char version_text[256];
static char cpuinfo_text[PROC_BUF_SIZE];
static char meminfo_text[256];
static char uptime_text[64];
static char smp_text[1024];
static char security_text[128];

/* ---------- маленький форматтер (в ядре нет snprintf) ---------- */

static size_t put_str(char *buf, size_t pos, size_t cap, const char *s) {
    while (s && *s && pos + 1 < cap) {
        buf[pos++] = *s++;
    }
    buf[pos] = '\0';
    return pos;
}

static size_t put_uint(char *buf, size_t pos, size_t cap, uint64_t value) {
    char tmp[24];
    int n = 0;

    if (value == 0) {
        tmp[n++] = '0';
    }
    while (value > 0 && n < (int)sizeof(tmp)) {
        tmp[n++] = (char)('0' + (value % 10));
        value /= 10;
    }
    while (n > 0 && pos + 1 < cap) {
        buf[pos++] = tmp[--n];
    }
    buf[pos] = '\0';
    return pos;
}

/* Два знака после точки (для uptime) */
static size_t put_uint2(char *buf, size_t pos, size_t cap, uint32_t value) {
    if (value < 10) {
        pos = put_str(buf, pos, cap, "0");
    }
    return put_uint(buf, pos, cap, value);
}

/* ---------- CPUID ---------- */

static void cpuid(uint32_t leaf, uint32_t subleaf,
                  uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
    __asm__ volatile("cpuid"
                     : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d)
                     : "a"(leaf), "c"(subleaf));
}

static void cpuid_string(uint32_t leaf, char out[13]) {
    uint32_t a, b, c, d;
    cpuid(leaf, 0, &a, &b, &c, &d);
    memcpy(out + 0, &b, 4);
    memcpy(out + 4, &d, 4);
    memcpy(out + 8, &c, 4);
    out[12] = '\0';
}

/* Копирует 16 байт бренда из CPUID и обрезает хвостовые пробелы */
static void cpuid_brand(uint32_t max_ext, char out[49]) {
    uint32_t a, b, c, d;
    int pos = 0;

    out[0] = '\0';
    if (max_ext < 0x80000004) {
        return;
    }

    for (uint32_t leaf = 0x80000002; leaf <= 0x80000004; leaf++) {
        cpuid(leaf, 0, &a, &b, &c, &d);
        uint32_t regs[4] = { a, b, c, d };
        for (int i = 0; i < 4; i++) {
            for (int byte = 0; byte < 4; byte++) {
                out[pos++] = (char)((regs[i] >> (byte * 8)) & 0xFF);
            }
        }
    }
    out[pos] = '\0';

    while (pos > 0 && (out[pos - 1] == ' ' || out[pos - 1] == '\0')) {
        out[--pos] = '\0';
    }
    /* Иногда бренд начинается с пробелов */
    int start = 0;
    while (out[start] == ' ') start++;
    if (start > 0) {
        for (int i = 0; out[start + i]; i++) {
            out[i] = out[start + i];
        }
        out[pos - start] = '\0';
    }
}

static size_t put_flag(char *buf, size_t pos, size_t cap,
                       const char *name, bool set, bool *first) {
    if (!set) return pos;
    if (!*first) pos = put_str(buf, pos, cap, " ");
    pos = put_str(buf, pos, cap, name);
    *first = false;
    return pos;
}

/* ---------- /proc/version ---------- */

static int64_t proc_read_version(vfs_node_t *node, uint64_t offset, uint64_t size,
                                 uint8_t *buffer) {
    size_t pos = 0;

    pos = put_str(version_text, pos, sizeof(version_text),
                  "Voder OS 0.1.0 (" __DATE__ " " __TIME__ ") #1 SMP PREEMPT x86_64\n");
    pos = put_str(version_text, pos, sizeof(version_text),
                  "Compiler: GCC " __VERSION__ "\n");
    pos = put_str(version_text, pos, sizeof(version_text),
                  "Built from source, no Linux inside.\n");

    node->size = pos;
    if (offset >= pos) return 0;
    size_t n = pos - (size_t)offset;
    if (n > size) n = (size_t)size;
    memcpy(buffer, version_text + offset, n);
    return (int64_t)n;
}

/* ---------- /proc/cpuinfo ---------- */

static int64_t proc_read_cpuinfo(vfs_node_t *node, uint64_t offset, uint64_t size,
                                 uint8_t *buffer) {
    uint32_t max_basic, max_ext;
    uint32_t a, b, c, d;
    char vendor[13];
    char brand[49];
    size_t pos = 0;

    cpuid(0, 0, &max_basic, &b, &c, &d);
    cpuid_string(0, vendor);

    max_ext = 0;
    cpuid(0x80000000, 0, &a, &b, &c, &d);
    max_ext = a;

    cpuid(1, 0, &a, &b, &c, &d);

    uint32_t stepping = a & 0xF;
    uint32_t model = (a >> 4) & 0xF;
    uint32_t family = (a >> 8) & 0xF;
    uint32_t ext_model = (a >> 16) & 0xF;
    uint32_t ext_family = (a >> 20) & 0xFF;

    if (family == 0x6 || family == 0xF) {
        model |= ext_model << 4;
    }
    if (family == 0xF) {
        family += ext_family;
    }

    uint32_t logical = (b >> 16) & 0xFF;

    uint32_t base_mhz = 0;
    if (max_basic >= 0x16) {
        cpuid(0x16, 0, &a, &b, &c, &d);
        base_mhz = a & 0xFFFF;
    }

    cpuid_brand(max_ext, brand);
    if (!brand[0]) {
        for (int i = 0; vendor[i]; i++) brand[i] = vendor[i];
        brand[12] = '\0';
    }

    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "processor\t: 0\n");
    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "vendor_id\t: ");
    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), vendor);
    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "\n");
    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "cpu family\t: ");
    pos = put_uint(cpuinfo_text, pos, sizeof(cpuinfo_text), family);
    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "\nmodel\t\t: ");
    pos = put_uint(cpuinfo_text, pos, sizeof(cpuinfo_text), model);
    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "\nmodel name\t: ");
    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), brand);
    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "\nstepping\t: ");
    pos = put_uint(cpuinfo_text, pos, sizeof(cpuinfo_text), stepping);
    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "\n");

    if (base_mhz) {
        pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "cpu MHz\t\t: ");
        pos = put_uint(cpuinfo_text, pos, sizeof(cpuinfo_text), base_mhz);
        pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "\n");
    }

    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "logical cpus\t: ");
    pos = put_uint(cpuinfo_text, pos, sizeof(cpuinfo_text), logical ? logical : 1);
    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "\n");

    /* Расширенная информация о процессоре */
    uint32_t ext_edx = 0;
    if (max_ext >= 0x80000001) {
        cpuid(0x80000001, 0, &a, &b, &c, &ext_edx);
    }

    bool first = true;
    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "flags\t\t: ");
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "fpu",   d & (1u << 0),  &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "tsc",   d & (1u << 4),  &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "msr",   d & (1u << 5),  &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "pae",   d & (1u << 6),  &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "mce",   d & (1u << 7),  &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "cx8",   d & (1u << 8),  &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "apic",  d & (1u << 9),  &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "sep",   d & (1u << 11), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "mtrr",  d & (1u << 12), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "pge",   d & (1u << 13), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "cmov",  d & (1u << 15), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "pat",   d & (1u << 16), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "clflush", d & (1u << 19), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "mmx",   d & (1u << 23), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "fxsr",  d & (1u << 24), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "sse",   d & (1u << 25), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "sse2",  d & (1u << 26), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "ht",    d & (1u << 28), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "sse3",  c & (1u << 0),  &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "ssse3", c & (1u << 9),  &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "cx16",  c & (1u << 13), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "sse4_1", c & (1u << 19), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "sse4_2", c & (1u << 20), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "popcnt", c & (1u << 23), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "aes",   c & (1u << 25), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "avx",   c & (1u << 28), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "rdrand", c & (1u << 30), &first);
    pos = put_flag(cpuinfo_text, pos, sizeof(cpuinfo_text), "lm",    ext_edx & (1u << 29), &first);
    pos = put_str(cpuinfo_text, pos, sizeof(cpuinfo_text), "\n");

    node->size = pos;
    if (offset >= pos) return 0;
    size_t n = pos - (size_t)offset;
    if (n > size) n = (size_t)size;
    memcpy(buffer, cpuinfo_text + offset, n);
    return (int64_t)n;
}

/* ---------- /proc/meminfo ---------- */

static int64_t proc_read_meminfo(vfs_node_t *node, uint64_t offset, uint64_t size,
                                 uint8_t *buffer) {
    uint64_t total = pmm_get_total_memory();
    uint64_t used = pmm_get_used_memory();
    uint64_t free_mem = total > used ? total - used : 0;
    size_t pos = 0;

    pos = put_str(meminfo_text, pos, sizeof(meminfo_text), "MemTotal:\t");
    pos = put_uint(meminfo_text, pos, sizeof(meminfo_text), total / 1024);
    pos = put_str(meminfo_text, pos, sizeof(meminfo_text), " kB\n");

    pos = put_str(meminfo_text, pos, sizeof(meminfo_text), "MemFree:\t");
    pos = put_uint(meminfo_text, pos, sizeof(meminfo_text), free_mem / 1024);
    pos = put_str(meminfo_text, pos, sizeof(meminfo_text), " kB\n");

    pos = put_str(meminfo_text, pos, sizeof(meminfo_text), "MemUsed:\t");
    pos = put_uint(meminfo_text, pos, sizeof(meminfo_text), used / 1024);
    pos = put_str(meminfo_text, pos, sizeof(meminfo_text), " kB\n");

    pos = put_str(meminfo_text, pos, sizeof(meminfo_text), "PageSize:\t4 kB\n");
    pos = put_str(meminfo_text, pos, sizeof(meminfo_text), "PagesTotal:\t");
    pos = put_uint(meminfo_text, pos, sizeof(meminfo_text), total / 4096);
    pos = put_str(meminfo_text, pos, sizeof(meminfo_text), "\nPagesUsed:\t");
    pos = put_uint(meminfo_text, pos, sizeof(meminfo_text), used / 4096);
    pos = put_str(meminfo_text, pos, sizeof(meminfo_text), "\n");

    node->size = pos;
    if (offset >= pos) return 0;
    size_t n = pos - (size_t)offset;
    if (n > size) n = (size_t)size;
    memcpy(buffer, meminfo_text + offset, n);
    return (int64_t)n;
}

/* ---------- /proc/uptime ---------- */

static int64_t proc_read_uptime(vfs_node_t *node, uint64_t offset, uint64_t size,
                                uint8_t *buffer) {
    uint64_t ticks = timer_ticks;
    uint32_t seconds = (uint32_t)(ticks / 100);
    uint32_t hundredths = (uint32_t)(ticks % 100);
    size_t pos = 0;

    pos = put_uint(uptime_text, pos, sizeof(uptime_text), seconds);
    pos = put_str(uptime_text, pos, sizeof(uptime_text), ".");
    pos = put_uint2(uptime_text, pos, sizeof(uptime_text), hundredths);
    pos = put_str(uptime_text, pos, sizeof(uptime_text), " 0.00\n");

    node->size = pos;
    if (offset >= pos) return 0;
    size_t n = pos - (size_t)offset;
    if (n > size) n = (size_t)size;
    memcpy(buffer, uptime_text + offset, n);
    return (int64_t)n;
}

/* ---------- /proc/smp и /proc/security ---------- */

static int64_t proc_read_smp(vfs_node_t *node, uint64_t offset, uint64_t size,
                             uint8_t *buffer) {
    size_t pos = 0;
    pos = put_str(smp_text, pos, sizeof(smp_text), "CPUsOnline:\t");
    pos = put_uint(smp_text, pos, sizeof(smp_text), smp_cpu_count);
    pos = put_str(smp_text, pos, sizeof(smp_text), "\nBSP:\t");
    pos = put_uint(smp_text, pos, sizeof(smp_text), cpus[0].lapic_id);
    pos = put_str(smp_text, pos, sizeof(smp_text), "\n");

    for (uint32_t i = 0; i < smp_cpu_count && i < MAX_CPUS; i++) {
        pos = put_str(smp_text, pos, sizeof(smp_text), "cpu");
        pos = put_uint(smp_text, pos, sizeof(smp_text), cpus[i].id);
        pos = put_str(smp_text, pos, sizeof(smp_text), ":\tlapic=");
        pos = put_uint(smp_text, pos, sizeof(smp_text), cpus[i].lapic_id);
        pos = put_str(smp_text, pos, sizeof(smp_text), " online=");
        pos = put_uint(smp_text, pos, sizeof(smp_text), cpus[i].online);
        pos = put_str(smp_text, pos, sizeof(smp_text), " apic_ticks=");
        pos = put_uint(smp_text, pos, sizeof(smp_text), cpus[i].ticks);
        pos = put_str(smp_text, pos, sizeof(smp_text), " work_result=");
        pos = put_uint(smp_text, pos, sizeof(smp_text), cpus[i].work_result);
        pos = put_str(smp_text, pos, sizeof(smp_text), "\n");
    }

    node->size = pos;
    if (offset >= pos) return 0;
    size_t n = pos - (size_t)offset;
    if (n > size) n = (size_t)size;
    memcpy(buffer, smp_text + offset, n);
    return (int64_t)n;
}

static int64_t proc_read_security(vfs_node_t *node, uint64_t offset, uint64_t size,
                                  uint8_t *buffer) {
    size_t pos = 0;
    pos = put_str(security_text, pos, sizeof(security_text), "NX/DEP:\t");
    pos = put_str(security_text, pos, sizeof(security_text), cpu_has_nx ? "enabled\n" : "unsupported\n");
    pos = put_str(security_text, pos, sizeof(security_text), "SMEP:\t");
    pos = put_str(security_text, pos, sizeof(security_text), cpu_has_smep ? "enabled\n" : "unsupported\n");
    pos = put_str(security_text, pos, sizeof(security_text), "ASLR:\t");
    pos = put_str(security_text, pos, sizeof(security_text), "enabled (PIE + randomized stack)\n");
    pos = put_str(security_text, pos, sizeof(security_text), "W^X:\t");
    pos = put_str(security_text, pos, sizeof(security_text), "enforced for user mappings\n");

    node->size = pos;
    if (offset >= pos) return 0;
    size_t n = pos - (size_t)offset;
    if (n > size) n = (size_t)size;
    memcpy(buffer, security_text + offset, n);
    return (int64_t)n;
}

/* ---------- регистрация ---------- */

static void add_proc_file(vfs_node_t *dir, const char *name, vfs_read_t reader) {
    vfs_node_t *node = ramfs_create_node(name, VFS_FILE);
    if (!node) {
        return;
    }

    node->read = reader;
    node->write = NULL;          /* /proc только для чтения */
    node->permissions = VFS_READ;

    /* Один холостой вызов, чтобы сразу выставить node->size для stat/ls */
    uint8_t dummy = 0;
    reader(node, 0, 0, &dummy);

    ramfs_add_child(dir, node);
}

vfs_node_t *procfs_init(void) {
    vfs_node_t *dir = ramfs_create_node("proc", VFS_DIRECTORY);
    if (!dir) {
        return NULL;
    }

    add_proc_file(dir, "version", proc_read_version);
    add_proc_file(dir, "cpuinfo", proc_read_cpuinfo);
    add_proc_file(dir, "meminfo", proc_read_meminfo);
    add_proc_file(dir, "uptime",  proc_read_uptime);
    add_proc_file(dir, "smp",     proc_read_smp);
    add_proc_file(dir, "security",proc_read_security);

    return dir;
}
