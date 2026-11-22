/* Voder OS - System Call Test Functions */

#include <stdint.h>
#include "include/syscall.h"

/* Inline syscall wrapper functions for testing */

static inline int64_t syscall0(uint64_t num) {
    int64_t ret;
    __asm__ volatile (
        "int $0x80"
        : "=a"(ret)
        : "a"(num)
        : "memory"
    );
    return ret;
}

static inline int64_t syscall1(uint64_t num, uint64_t arg1) {
    int64_t ret;
    __asm__ volatile (
        "int $0x80"
        : "=a"(ret)
        : "a"(num), "D"(arg1)
        : "memory"
    );
    return ret;
}

static inline int64_t syscall3(uint64_t num, uint64_t arg1, uint64_t arg2, uint64_t arg3) {
    int64_t ret;
    __asm__ volatile (
        "int $0x80"
        : "=a"(ret)
        : "a"(num), "D"(arg1), "S"(arg2), "d"(arg3)
        : "memory"
    );
    return ret;
}

/* Test syscall wrappers */

int64_t test_getpid(void) {
    return syscall0(SYS_GETPID);
}

int64_t test_gettime(void) {
    return syscall0(SYS_GETTIME);
}

int64_t test_putchar(char c) {
    return syscall1(SYS_PUTCHAR, (uint64_t)c);
}

int64_t test_write(int fd, const char *buf, uint64_t count) {
    return syscall3(SYS_WRITE, (uint64_t)fd, (uint64_t)buf, count);
}

int64_t test_yield(void) {
    return syscall0(SYS_YIELD);
}

/* Test function that uses syscalls */
void syscall_test(void) {
    /* Test SYS_GETPID */
    int64_t pid = test_getpid();
    
    /* Test SYS_PUTCHAR */
    test_putchar('[');
    test_putchar('S');
    test_putchar('C');
    test_putchar(':');
    test_putchar('0' + (char)pid);
    test_putchar(']');
    test_putchar(' ');
    
    /* Test SYS_WRITE */
    const char *msg = "Syscall works!\n";
    test_write(1, msg, 15);
    
    /* Test SYS_GETTIME */
    int64_t time = test_gettime();
    (void)time; /* Use the value to avoid warning */
    
    /* Test SYS_YIELD */
    test_yield();
}
