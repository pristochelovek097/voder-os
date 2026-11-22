/* Voder OS Process Management */

#ifndef _PROCESS_H
#define _PROCESS_H

#include <stdint.h>
#include <stdbool.h>

/* Process states */
typedef enum {
    PROCESS_READY,
    PROCESS_RUNNING,
    PROCESS_BLOCKED,
    PROCESS_TERMINATED
} process_state_t;

/* CPU registers state */
typedef struct {
    uint64_t rax, rbx, rcx, rdx;
    uint64_t rsi, rdi, rbp, rsp;
    uint64_t r8, r9, r10, r11;
    uint64_t r12, r13, r14, r15;
    uint64_t rip;
    uint64_t rflags;
    uint64_t cr3;  /* Page directory base */
} registers_t;

#define MAX_PROCESSES 64

/* Process Control Block */
typedef struct process {
    uint32_t pid;                    /* Process ID */
    char name[32];                   /* Process name */
    process_state_t state;           /* Current state */
    registers_t regs;                /* Saved registers */
    uint64_t kernel_stack;           /* Kernel stack pointer */
    uint64_t kernel_stack_base;      /* Base of kernel stack (for TSS.rsp0) */
    uint64_t user_stack;             /* User stack pointer */
    uint64_t user_stack_top;         /* Randomized top of user stack */
    uint64_t load_bias;              /* ASLR load bias for PIE images */
    uint32_t priority;               /* Process priority */
    uint64_t time_slice;             /* Remaining time slice */
    struct process *next;            /* Next process in queue */
} process_t;

/* Process management functions */
void process_init(void);
process_t *process_create(const char *name, void (*entry)(void));
void process_destroy(process_t *proc);
void process_switch(process_t *from, process_t *to);
process_t *process_get_current(void);
void process_set_current(process_t *proc);

/* Address space management */
int process_setup_address_space(process_t *proc);
void process_destroy_address_space(process_t *proc);
/* Освободить всё мёртвого процесса: user-страницы + таблицы + kernel stack + слот */
void process_release(uint32_t pid);
int process_map_page(process_t *proc, uint64_t virt_addr, uint64_t phys_addr, uint64_t flags);
int process_unmap_page(process_t *proc, uint64_t virt_addr);
int process_setup_user_stack(process_t *proc);
int process_load_segment(process_t *proc, uint64_t virt_addr, const void *data,
                        uint64_t file_size, uint64_t mem_size, uint64_t flags);

/* User mode execution */
void process_execute_user(process_t *proc);

/* Scheduler functions */
void scheduler_init(void);
void scheduler_add(process_t *proc);
void scheduler_remove(process_t *proc);
void scheduler_schedule(void);
void scheduler_tick(void);

/* RTOS Features */
typedef struct {
    int locked;
    int owner_pid;
} kmutex_t;

typedef struct {
    int messages[16];
    int head;
    int tail;
    kmutex_t lock;
} kqueue_t;

void kmutex_lock(kmutex_t *m);
void kmutex_unlock(kmutex_t *m);
void kqueue_send(kqueue_t *q, int msg);
int kqueue_receive(kqueue_t *q);
process_t *process_create_kthread(const char *name, void (*entry)(void));

#endif /* _PROCESS_H */
