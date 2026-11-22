/* Voder OS - System Call Implementation */

#include <stdint.h>
#include <stddef.h>
#include "include/syscall.h"
#include "include/vfs.h"
#include "include/ramfs.h"
#include "include/process.h"

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

/* External functions and variables from kernel_preemptive.c */
extern void serial_write(const char *str);
extern void serial_putc(char c);
extern void fb_putchar(char c, uint8_t vga_color);
extern void fb_clear_screen(void);
extern volatile uint64_t timer_ticks;
extern volatile int current_process_idx;

/* System call handlers */

/* SYS_EXIT - Terminate current process */
static int64_t sys_exit(uint64_t exit_code, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg2;
    (void)arg3;
    (void)arg4;
    
    serial_write("[SYSCALL] Process exit with code: ");
    
    extern process_t *current_process;
    if (current_process) {
        if (current_process->pid == 1) {
            serial_write("\nKERNEL PANIC: Init process exited!\n");
            while (1) { __asm__ volatile("cli; hlt"); }
        }
        current_process->state = PROCESS_TERMINATED;
    }
    
    /* Wait for next timer interrupt to switch away */
    while (1) {
        __asm__ volatile("hlt");
    }
    
    return (int64_t)exit_code;
}

/* SYS_WRITE - Write to file descriptor */
static int64_t sys_write(uint64_t fd, uint64_t buf, uint64_t count, uint64_t arg4) {
    (void)arg4;
    
    /* For now, only support stdout (fd=1) and stderr (fd=2) */
    if (fd != 1 && fd != 2) {
        return -1; /* Invalid file descriptor */
    }
    
    const char *buffer = (const char *)buf;
    
    /* Write to framebuffer and serial */
    for (uint64_t i = 0; i < count; i++) {
        char c = buffer[i];
        fb_putchar(c, 0x0F); /* White color */
        
        /* Write to serial */
        serial_putc(c);
    }
    
    return (int64_t)count;
}

extern int keyboard_getc(void);

/* SYS_READ - Read from file descriptor */
static int64_t sys_read(uint64_t fd, uint64_t buf, uint64_t count, uint64_t arg4) {
    (void)arg4;
    
    if (fd != 0) {
        return vfs_read_fd((int)fd, (uint8_t *)buf, count);
    }
    
    char *buffer = (char *)buf;
    uint64_t read_bytes = 0;
    
    while (read_bytes < count) {
        int c = keyboard_getc();
        if (c != -1) {
            if (c == '\b' || c == 0x7F) {
                /* Handle backspace */
                if (read_bytes > 0) {
                    read_bytes--;
                    fb_putchar('\b', 0x0F);
                    /* Erase on serial terminal too */
                    serial_putc('\b');
                    serial_putc(' ');
                    serial_putc('\b');
                }
            } else if (c == '\r') {
                /* Convert CR to LF */
                c = '\n';
                buffer[read_bytes++] = c;
                fb_putchar(c, 0x0F);
                serial_putc(c);
                break;
            } else {
                buffer[read_bytes++] = c;
                fb_putchar(c, 0x0F); /* Echo character to fb */
                /* Echo to serial */
                serial_putc(c);
                if (c == '\n') break; /* Return on newline */
            }
        } else {
            /* Sleep until next interrupt to prevent 100% CPU lockup in QEMU */
            __asm__ volatile("hlt");
        }
    }
    
    return read_bytes;
}

/* SYS_GETPID - Get current process ID */
static int64_t sys_getpid(uint64_t arg1, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg1;
    (void)arg2;
    (void)arg3;
    (void)arg4;
    
    return (int64_t)current_process_idx;
}

/* SYS_SLEEP - Sleep for specified milliseconds */
static int64_t sys_sleep(uint64_t milliseconds, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg2;
    (void)arg3;
    (void)arg4;
    
    /* Calculate target tick count (PIT runs at 100 Hz = 10ms per tick) */
    uint64_t ticks_to_sleep = milliseconds / 10;
    uint64_t target_tick = timer_ticks + ticks_to_sleep;
    
    /* Sleep until target tick */
    while (timer_ticks < target_tick) {
        __asm__ volatile("hlt");
    }
    
    return 0;
}

/* SYS_YIELD - Yield CPU to next process */
static int64_t sys_yield(uint64_t arg1, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg1;
    (void)arg2;
    (void)arg3;
    (void)arg4;
    
    /* Trigger timer interrupt to force context switch */
    __asm__ volatile("int $0x20");
    
    return 0;
}

/* SYS_GETTIME - Get system time in ticks */
static int64_t sys_gettime(uint64_t arg1, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg1;
    (void)arg2;
    (void)arg3;
    (void)arg4;
    
    return (int64_t)timer_ticks;
}

/* SYS_PUTCHAR - Write single character to console */
static int64_t sys_putchar(uint64_t c, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg2;
    (void)arg3;
    (void)arg4;
    
    fb_putchar((char)c, 0x0F); /* White color */
    return 0;
}

/* SYS_READDIR - Read directory entry */
static int64_t sys_readdir(uint64_t path_ptr, uint64_t index, uint64_t buf_ptr, uint64_t buf_size) {
    const char *path = (const char *)path_ptr;
    char *buf = (char *)buf_ptr;
    
    if (!path || !buf || buf_size == 0) return -1;
    
    vfs_node_t *node = vfs_resolve_path(path);
    if (!node || (node->type & VFS_DIRECTORY) == 0) return -1;
    
    dirent_t *dirent = vfs_readdir(node, index);
    if (!dirent) return 0; /* No more entries */
    
    int i = 0;
    while (i < (int)buf_size - 1 && dirent->name[i]) {
        buf[i] = dirent->name[i];
        i++;
    }
    buf[i] = '\0';
    return 1;
}

extern void *kmalloc(size_t size);
extern void kfree(void *ptr);
extern int elf_load_process(process_t *proc, const uint8_t *elf_data);
extern void scheduler_add(process_t *proc);
extern int process_is_alive(uint32_t pid);

/* Буфер под ELF для spawn: один на систему, переиспользуется. */
#define SPAWN_BUFFER_SIZE (128 * 1024)
static uint8_t spawn_buffer[SPAWN_BUFFER_SIZE] __attribute__((aligned(16)));

/* SYS_SPAWN - Spawn a new process from ELF file */
static int64_t sys_spawn(uint64_t path_ptr, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg2; (void)arg3; (void)arg4;
    const char *path = (const char *)path_ptr;
    if (!path) return -1;
    
    vfs_node_t *node = vfs_resolve_path(path);
    
    // Resolve symlink
    while (node && (node->type == VFS_SYMLINK) && node->ptr) {
        node = node->ptr;
    }
    
    if (!node || (node->type & VFS_FILE) == 0) return -1;

    /* Отдельный статический буфер: kmalloc в ядре — bump-аллокатор без free,
       поэтому копирование каждого ELF через него быстро исчерпывало 64 КБ. */
    if (node->size == 0 || node->size > SPAWN_BUFFER_SIZE) return -1;
    uint8_t *buffer = spawn_buffer;

    if (vfs_read(node, 0, node->size, buffer) != (int64_t)node->size) {
        return -1;
    }
    
// Extract base name from path for process name
    const char *name = path;
    for (int i = 0; path[i]; i++) {
        if (path[i] == '/') name = path + i + 1;
    }
    
    // We will just do a synchronous exec by calling elf_load_process on the current process
    // Wait, process_get_current() doesn't exist. We don't have a current_process pointer.
    // Instead of reusing the process, let's just create a new one and process_execute_user it directly!
    // This will never return, effectively "exec"ing into the new process.
    
    process_t *proc = process_create(name, NULL);
    if (!proc) {
        return -1;
    }
    
    if (elf_load_process(proc, buffer) != 0) {
        return -1;
    }
    
    return proc->pid;
}

/* SYS_WAITPID - Wait for process to terminate */
static int64_t sys_waitpid(uint64_t pid_val, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg2; (void)arg3; (void)arg4;
    
    int pid = (int)pid_val;
    extern int process_is_alive(uint32_t pid);
    
    // Block until the process is no longer alive
    while (process_is_alive(pid)) {
        // Sleep until next interrupt
        __asm__ volatile("hlt");
    }
    
    return 0;
}

static int64_t sys_open(uint64_t path_ptr, uint64_t flags, uint64_t arg3, uint64_t arg4) {
    (void)arg3; (void)arg4;
    return vfs_open_fd((const char *)path_ptr, (uint32_t)flags);
}

static int64_t sys_close(uint64_t fd, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg2; (void)arg3; (void)arg4;
    vfs_close_fd((int)fd);
    return 0;
}

extern void fb_draw_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);

static int64_t sys_draw_rect(uint64_t packed_xy, uint64_t packed_wh, uint64_t color, uint64_t arg4) {
    (void)arg4;
    uint32_t x = packed_xy >> 32;
    uint32_t y = packed_xy & 0xFFFFFFFF;
    uint32_t w = packed_wh >> 32;
    uint32_t h = packed_wh & 0xFFFFFFFF;
    
    fb_draw_rect(x, y, w, h, (uint32_t)color);
    return 0;
}

extern process_t process_pool[];
extern bool process_used[];

/* SYS_PS - Get process info by index */
static int64_t sys_ps(uint64_t index, uint64_t buf_ptr, uint64_t arg3, uint64_t arg4) {
    (void)arg3;
    (void)arg4;
    
    if (index >= 64) return 0; // MAX_PROCESSES
    
    // Find the next used process starting at index
    int i = (int)index;
    while (i < 64) {
        if (process_used[i] && process_pool[i].state != 3 /*PROCESS_TERMINATED*/) {
            struct {
                int pid;
                char name[32];
                int state;
            } *info = (void*)buf_ptr;
            
            info->pid = process_pool[i].pid;
            for(int j=0; j<32; j++) info->name[j] = process_pool[i].name[j];
            info->state = process_pool[i].state;
            return i + 1; // Return next index to query
        }
        i++;
    }
    return 0; // No more processes
}

/* ---------- mkdir / unlink / stat / uptime / reboot ---------- */

/* Структура должна совпадать с struct vfs_stat в userspace/ulibc/include/unistd.h */
typedef struct {
    int32_t type;
    uint32_t pad;
    uint64_t size;
    char name[VFS_MAX_NAME];
} syscall_stat_t;

static size_t k_strlen(const char *s) {
    size_t n = 0;
    while (s && s[n]) n++;
    return n;
}

/* Разбивает путь на каталог и имя: "/a/b" -> ("/a", "b") */
static int split_path(const char *path, char *parent, size_t parent_size,
                      char *name, size_t name_size) {
    if (!path || !*path) return -1;

    const char *slash = 0;
    for (const char *p = path; *p; p++) {
        if (*p == '/') slash = p;
    }

    const char *base = slash ? slash + 1 : path;
    size_t plen = slash ? (size_t)(slash - path) : 0;

    if (!*base) return -1;
    if (k_strlen(base) >= name_size) return -1;

    if (plen == 0) {
        parent[0] = '/';
        parent[1] = '\0';
    } else {
        if (plen >= parent_size) return -1;
        for (size_t i = 0; i < plen; i++) parent[i] = path[i];
        parent[plen] = '\0';
    }

    size_t i = 0;
    while (base[i] && i + 1 < name_size) {
        name[i] = base[i];
        i++;
    }
    name[i] = '\0';
    return 0;
}

/* SYS_MKDIR - создать каталог */
static int64_t sys_mkdir(uint64_t path_ptr, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg2; (void)arg3; (void)arg4;
    const char *path = (const char *)path_ptr;

    char parent[VFS_MAX_PATH];
    char name[VFS_MAX_NAME];
    if (split_path(path, parent, sizeof(parent), name, sizeof(name)) != 0) return -1;

    vfs_node_t *dir = vfs_resolve_path(parent);
    if (!dir || (dir->type & VFS_DIRECTORY) == 0) return -1;
    if (vfs_finddir(dir, name)) return -1;

    vfs_node_t *node = ramfs_create_node(name, VFS_DIRECTORY);
    if (!node) return -1;
    if (ramfs_add_child(dir, node) != 0) return -1;
    return 0;
}

/* SYS_UNLINK - удалить файл или пустой каталог */
static int64_t sys_unlink(uint64_t path_ptr, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg2; (void)arg3; (void)arg4;
    const char *path = (const char *)path_ptr;

    char parent[VFS_MAX_PATH];
    char name[VFS_MAX_NAME];
    if (split_path(path, parent, sizeof(parent), name, sizeof(name)) != 0) return -1;

    vfs_node_t *dir = vfs_resolve_path(parent);
    if (!dir || (dir->type & VFS_DIRECTORY) == 0) return -1;
    return ramfs_remove_child(dir, name);
}

/* SYS_STAT - метаданные файла */
static int64_t sys_stat(uint64_t path_ptr, uint64_t st_ptr, uint64_t arg3, uint64_t arg4) {
    (void)arg3; (void)arg4;
    vfs_node_t *node = vfs_resolve_path((const char *)path_ptr);
    if (!node || !st_ptr) return -1;

    syscall_stat_t *st = (syscall_stat_t *)st_ptr;
    st->type = (int32_t)node->type;
    st->pad = 0;
    st->size = node->size;

    size_t i = 0;
    while (node->name[i] && i + 1 < VFS_MAX_NAME) {
        st->name[i] = node->name[i];
        i++;
    }
    st->name[i] = '\0';
    return 0;
}

/* SYS_UPTIME - миллисекунды с момента загрузки (PIT работает на 100 Гц) */
static int64_t sys_uptime(uint64_t arg1, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg1; (void)arg2; (void)arg3; (void)arg4;
    return (int64_t)(timer_ticks * 10ULL);
}

/* SYS_REBOOT - перезагрузка через контроллер клавиатуры */
static int64_t sys_reboot(uint64_t arg1, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg1; (void)arg2; (void)arg3; (void)arg4;
    serial_write("[SYS] reboot requested\n");
    while (inb(0x64) & 0x02) { }
    outb(0x64, 0xFE);
    for (;;) {
        __asm__ volatile("hlt");
    }
    return 0;
}

/* SYS_CLEAR - очистка экрана */
static int64_t sys_clear(uint64_t arg1, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    (void)arg1; (void)arg2; (void)arg3; (void)arg4;
    fb_clear_screen();
    return 0;
}

/* System call table */
static syscall_handler_t syscall_table[MAX_SYSCALLS] = {
    [SYS_EXIT]    = sys_exit,
    [SYS_WRITE]   = sys_write,
    [SYS_READ]    = sys_read,
    [SYS_GETPID]  = sys_getpid,
    [SYS_SLEEP]   = sys_sleep,
    [SYS_YIELD]   = sys_yield,
    [SYS_GETTIME] = sys_gettime,
    [SYS_PUTCHAR] = sys_putchar,
    [SYS_READDIR] = sys_readdir,
    [SYS_SPAWN]   = sys_spawn,
    [SYS_WAITPID] = sys_waitpid,
    [SYS_OPEN]    = sys_open,
    [SYS_CLOSE]   = sys_close,
    [SYS_DRAW_RECT] = sys_draw_rect,
    [SYS_PS]      = sys_ps,
    [SYS_MKDIR]   = sys_mkdir,
    [SYS_UNLINK]  = sys_unlink,
    [SYS_STAT]    = sys_stat,
    [SYS_UPTIME]  = sys_uptime,
    [SYS_REBOOT]  = sys_reboot,
    [SYS_CLEAR]   = sys_clear,
};

/* Initialize system call interface */
void syscall_init(void) {
    serial_write("[OK] System calls initialized\n");
    
    /* TODO: Set up syscall MSRs for fast system calls */
    /* For now, we'll use int 0x80 */
}

/* Dispatch system call */
int64_t syscall_dispatch(uint64_t syscall_num, uint64_t arg1, uint64_t arg2, uint64_t arg3, uint64_t arg4) {
    /* Validate syscall number */
    if (syscall_num >= MAX_SYSCALLS || syscall_table[syscall_num] == NULL) {
        serial_write("[ERROR] Invalid syscall number: ");
        /* Print syscall number in hex */
        char hex[] = "0123456789ABCDEF";
        char buf[17];
        buf[16] = '\0';
        for (int i = 15; i >= 0; i--) {
            buf[i] = hex[syscall_num & 0xF];
            syscall_num >>= 4;
        }
        serial_write("0x");
        serial_write(buf);
        serial_write("\n");
        return -1;
    }
    
    /* Call the handler */
    return syscall_table[syscall_num](arg1, arg2, arg3, arg4);
}
