/* Voder OS - маленький кооперативный RTOS
 *
 * Зелёные потоки на setjmp/longjmp, но с настоящим планировщиком:
 *   - приоритеты (больше число = важнее);
 *   - round-robin среди задач одного приоритета;
 *   - vTaskDelay спит по uptime_ms(), а не крутит пустой цикл;
 *   - счётчики yield/переключений/простоев.
 */

#include "rtos.h"
#include <unistd.h>
#include <stdio.h>
#include <string.h>

#define MAX_TASKS 16
#define TASK_STACK_SIZE 16384

typedef struct {
    jmp_buf ctx;
    void *stack;
    TaskFunction_t func;
    void *param;
    int priority;
    bool active;
    bool ready;
    unsigned long wake_ms;
} rtos_task_t;

static rtos_task_t tasks[MAX_TASKS];
static char task_stacks[MAX_TASKS][TASK_STACK_SIZE];
static int current_task = -1;
static int num_tasks = 0;
static jmp_buf main_ctx;

static unsigned long stat_yields = 0;
static unsigned long stat_switches = 0;
static unsigned long stat_idle_waits = 0;
static unsigned int  stat_created = 0;
static unsigned int  stat_finished = 0;

static void schedule_next(void);

/* ---------- внутренние помощники ---------- */

static bool time_reached(unsigned long deadline) {
    return (long)(uptime_ms() - deadline) >= 0;
}

static void task_wrapper(void) {
    if (current_task >= 0 && current_task < MAX_TASKS) {
        rtos_task_t *t = &tasks[current_task];
        t->func(t->param);
        t->active = false;
        t->ready = false;
        stat_finished++;
    }
    taskYIELD(); /* задача завершилась — уступаем следующей */
}

/* ---------- планировщик ---------- */

static void schedule_next(void) {
    for (;;) {
        int best_prio = -1;

        for (int i = 0; i < num_tasks; i++) {
            if (tasks[i].active && tasks[i].ready && tasks[i].priority > best_prio) {
                best_prio = tasks[i].priority;
            }
        }

        if (best_prio < 0) {
            /* Никто не готов: ждём ближайшее пробуждение. */
            unsigned long earliest = 0;
            bool have_sleeper = false;

            for (int i = 0; i < num_tasks; i++) {
                if (!tasks[i].active) continue;
                if (!have_sleeper || tasks[i].wake_ms < earliest) {
                    earliest = tasks[i].wake_ms;
                    have_sleeper = true;
                }
            }

            if (!have_sleeper) {
                longjmp(main_ctx, 1); /* все задачи завершились */
            }

            stat_idle_waits++;
            while (!time_reached(earliest)) {
                /* кооперативное ожидание: другие задачи и так не готовы */
            }

            for (int i = 0; i < num_tasks; i++) {
                if (tasks[i].active && !tasks[i].ready && time_reached(tasks[i].wake_ms)) {
                    tasks[i].ready = true;
                }
            }
            continue;
        }

        /* Выбираем следующую задачу с лучшим приоритетом, начиная после текущей. */
        int next = -1;
        for (int step = 1; step <= num_tasks; step++) {
            int idx = (current_task + step + num_tasks) % num_tasks;
            if (tasks[idx].active && tasks[idx].ready && tasks[idx].priority == best_prio) {
                next = idx;
                break;
            }
        }

        if (next < 0) {
            return;
        }
        if (next == current_task) {
            return; /* текущая задача остаётся самой важной */
        }

        current_task = next;
        tasks[next].ready = true;
        stat_switches++;
        longjmp(tasks[next].ctx, 1);
    }
}

/* ---------- публичный API ---------- */

void xTaskCreate(TaskFunction_t pxTaskCode, const char *pcName, unsigned short usStackDepth,
                 void *pvParameters, unsigned int uxPriority, TaskHandle_t *pxCreatedTask) {
    (void)pcName;
    (void)usStackDepth;

    int id = -1;
    for (int i = 0; i < num_tasks; i++) {
        if (!tasks[i].active) {
            id = i;
            break;
        }
    }
    if (id < 0) {
        if (num_tasks >= MAX_TASKS) return;
        id = num_tasks++;
    }

    tasks[id].func = pxTaskCode;
    tasks[id].param = pvParameters;
    tasks[id].priority = (int)uxPriority;
    tasks[id].active = true;
    tasks[id].ready = true;
    tasks[id].wake_ms = 0;
    tasks[id].stack = task_stacks[id];

    /* Настраиваем jmp_buf: RSP на вершину стека, RIP на task_wrapper. */
    unsigned long *sp = (unsigned long *)(task_stacks[id] + TASK_STACK_SIZE);
    sp--;
    *sp = (unsigned long)task_wrapper;
    memset(tasks[id].ctx, 0, sizeof(jmp_buf));
    tasks[id].ctx[0].registers[6] = (unsigned long)sp;         /* RSP */
    tasks[id].ctx[0].registers[7] = (unsigned long)task_wrapper; /* RIP */

    stat_created++;

    if (pxCreatedTask) {
        *pxCreatedTask = &tasks[id];
    }
}

void vTaskStartScheduler(void) {
    if (num_tasks == 0) return;

    current_task = -1;
    if (setjmp(main_ctx) == 0) {
        schedule_next();
    }
}

void taskYIELD(void) {
    if (current_task < 0) return;

    stat_yields++;
    if (setjmp(tasks[current_task].ctx) == 0) {
        schedule_next();
    }
}

void vTaskDelay(unsigned int xTicksToDelay) {
    if (current_task < 0) {
        /* Вне планировщика — обычное ожидание по системным часам. */
        unsigned long deadline = uptime_ms() + xTicksToDelay;
        while (!time_reached(deadline)) { }
        return;
    }

    tasks[current_task].wake_ms = uptime_ms() + xTicksToDelay;
    tasks[current_task].ready = false;
    taskYIELD();
}

void rtos_reset(void) {
    for (int i = 0; i < num_tasks; i++) {
        if (tasks[i].active) return; /* нельзя сбрасывать работающий планировщик */
    }

    num_tasks = 0;
    current_task = -1;
    stat_yields = 0;
    stat_switches = 0;
    stat_idle_waits = 0;
    stat_created = 0;
    stat_finished = 0;
}

void rtos_get_stats(rtos_stats_t *stats) {
    if (!stats) return;

    stats->yields = stat_yields;
    stats->switches = stat_switches;
    stats->idle_waits = stat_idle_waits;
    stats->created = stat_created;
    stats->finished = stat_finished;
}
