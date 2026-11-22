#ifndef _UNISTD_H
#define _UNISTD_H

#include <stddef.h>

long read(int fd, void *buf, size_t count);
long write(int fd, const void *buf, size_t count);
void _exit(int status);
int getpid(void);
unsigned int sleep(unsigned int seconds);
unsigned int msleep(unsigned int milliseconds);
int listdir(const char *path, int index, char *buf, size_t buf_size);
int spawn(const char *path);
int waitpid(int pid);
#define SYS_DRAW_RECT 13
#define SYS_PS 14

struct process_info {
    int pid;
    char name[32];
    int state;
};

int get_process_info(int index, struct process_info *info);

int open(const char *path, int flags);
int close(int fd);
void draw_rect(unsigned int x, unsigned int y, unsigned int w, unsigned int h, unsigned int color);

/* Метаданные файла; раскладка совпадает с syscall_stat_t в ядре */
struct vfs_stat {
    int type;
    unsigned int pad;
    unsigned long long size;
    char name[64];
};

#define VFS_STAT_FILE 0x01
#define VFS_STAT_DIR  0x02

int mkdir(const char *path);
int unlink(const char *path);
int stat(const char *path, struct vfs_stat *st);
unsigned long uptime_ms(void);
void reboot(void);
void clear_screen(void);

#endif
