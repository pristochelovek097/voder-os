#ifndef _SYSCALLS_H
#define _SYSCALLS_H

#define SYS_EXIT   0
#define SYS_WRITE  1
#define SYS_READ   2
#define SYS_GETPID 3
#define SYS_SLEEP  4
#define SYS_READDIR 8
#define SYS_SPAWN   9
#define SYS_WAITPID 10
#define SYS_OPEN    11
#define SYS_CLOSE   12
#define SYS_MKDIR   15
#define SYS_UNLINK  16
#define SYS_STAT    17
#define SYS_UPTIME  18
#define SYS_REBOOT  19
#define SYS_CLEAR   20

static inline long syscall0(long num) {
    long ret;
    __asm__ volatile ("int $0x80" : "=a"(ret) : "a"(num) : "memory", "rcx", "r11");
    return ret;
}

static inline long syscall1(long num, long a1) {
    long ret;
    __asm__ volatile ("int $0x80" : "=a"(ret) : "a"(num), "D"(a1) : "memory", "rcx", "r11");
    return ret;
}

static inline long syscall2(long num, long a1, long a2) {
    long ret;
    __asm__ volatile ("int $0x80" : "=a"(ret) : "a"(num), "D"(a1), "S"(a2) : "memory", "rcx", "r11");
    return ret;
}

static inline long syscall3(long num, long a1, long a2, long a3) {
    long ret;
    __asm__ volatile ("int $0x80" : "=a"(ret) : "a"(num), "D"(a1), "S"(a2), "d"(a3) : "memory", "rcx", "r11");
    return ret;
}

static inline long syscall4(long num, long a1, long a2, long a3, long a4) {
    long ret;
    /* r10 is used for 4th argument in System V AMD64 ABI kernel syscalls (since rcx is clobbered) 
       Wait, our syscall_entry.asm reads arg4 from r10: mov r8, [rsp + 80] ; arg4 (saved r10)
    */
    register long r10 __asm__("r10") = a4;
    __asm__ volatile ("int $0x80" : "=a"(ret) : "a"(num), "D"(a1), "S"(a2), "d"(a3), "r"(r10) : "memory", "rcx", "r11");
    return ret;
}

#endif
