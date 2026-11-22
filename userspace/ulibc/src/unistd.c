#include <unistd.h>
#include "syscalls.h"
#include <stdint.h>

long read(int fd, void *buf, size_t count) {
    return syscall3(SYS_READ, fd, (long)buf, count);
}

long write(int fd, const void *buf, size_t count) {
    return syscall3(SYS_WRITE, fd, (long)buf, count);
}

void _exit(int status) {
    syscall1(SYS_EXIT, status);
    while (1);
}

int getpid(void) {
    return (int)syscall0(SYS_GETPID);
}

unsigned int sleep(unsigned int seconds) {
    syscall1(SYS_SLEEP, seconds * 1000);
    return 0;
}

unsigned int msleep(unsigned int milliseconds) {
    syscall1(SYS_SLEEP, milliseconds);
    return 0;
}

int listdir(const char *path, int index, char *buf, size_t buf_size) {
    return (int)syscall4(SYS_READDIR, (long)path, index, (long)buf, buf_size);
}

int spawn(const char *path) {
    return (int)syscall1(SYS_SPAWN, (long)path);
}

int waitpid(int pid) {
    return (int)syscall1(SYS_WAITPID, pid);
}

int open(const char *pathname, int flags) {
    return (int)syscall2(SYS_OPEN, (long)pathname, flags);
}

int close(int fd) {
    return syscall2(12, (uint64_t)fd, 0); // SYS_CLOSE
}

void draw_rect(unsigned int x, unsigned int y, unsigned int w, unsigned int h, unsigned int color) {
    uint64_t packed_xy = ((uint64_t)x << 32) | y;
    uint64_t packed_wh = ((uint64_t)w << 32) | h;
    syscall3(13, packed_xy, packed_wh, (uint64_t)color);
}

int get_process_info(int index, struct process_info *info) {
    return (int)syscall2(14, index, (long)info); // SYS_PS = 14
}

int mkdir(const char *path) {
    return (int)syscall1(SYS_MKDIR, (long)path);
}

int unlink(const char *path) {
    return (int)syscall1(SYS_UNLINK, (long)path);
}

int stat(const char *path, struct vfs_stat *st) {
    return (int)syscall2(SYS_STAT, (long)path, (long)st);
}

unsigned long uptime_ms(void) {
    return (unsigned long)syscall0(SYS_UPTIME);
}

void reboot(void) {
    syscall0(SYS_REBOOT);
}

void clear_screen(void) {
    syscall0(SYS_CLEAR);
}
