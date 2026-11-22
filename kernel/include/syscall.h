/* Voder OS - System Call Interface */

#ifndef _SYSCALL_H
#define _SYSCALL_H

#include <stdint.h>
#include <stddef.h>

/* System call numbers */
#define SYS_EXIT        0   /* Exit process */
#define SYS_WRITE       1   /* Write to output */
#define SYS_READ        2   /* Read from input */
#define SYS_GETPID      3   /* Get process ID */
#define SYS_SLEEP       4   /* Sleep for milliseconds */
#define SYS_YIELD       5   /* Yield CPU to other process */
#define SYS_GETTIME     6   /* Get system time in ticks */
#define SYS_PUTCHAR     7   /* Put character to screen */
#define SYS_READDIR     8   /* Read directory entry */
#define SYS_SPAWN       9   /* Spawn new process from ELF file */
#define SYS_WAITPID     10  /* Wait for process to terminate */
#define SYS_OPEN        11  /* Open a file */
#define SYS_CLOSE       12  /* Close a file descriptor */
#define SYS_DRAW_RECT   13  /* Draw a rectangle to screen */
#define SYS_PS          14  /* Get process information */
#define SYS_MKDIR       15  /* Create directory */
#define SYS_UNLINK      16  /* Remove file or empty directory */
#define SYS_STAT        17  /* Get file metadata */
#define SYS_UPTIME      18  /* Milliseconds since boot */
#define SYS_REBOOT      19  /* Reboot machine */
#define SYS_CLEAR       20  /* Clear screen */

/* Maximum number of system calls */
#define MAX_SYSCALLS    256

/* System call handler function pointer type */
typedef int64_t (*syscall_handler_t)(uint64_t arg1, uint64_t arg2, uint64_t arg3, uint64_t arg4);

/* Initialize system call interface */
void syscall_init(void);

/* System call dispatcher (called from assembly) */
int64_t syscall_dispatch(uint64_t syscall_num, uint64_t arg1, uint64_t arg2, uint64_t arg3, uint64_t arg4);

#endif /* _SYSCALL_H */
