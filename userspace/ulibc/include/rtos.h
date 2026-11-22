#ifndef _RTOS_H
#define _RTOS_H

#include <setjmp.h>
#include <stdbool.h>
#include <stddef.h>

typedef void (*TaskFunction_t)(void *pvParameters);
typedef void* TaskHandle_t;

/* Статистика планировщика (накапливается между запусками) */
typedef struct {
    unsigned long yields;       /* сколько раз задачи отдавали CPU */
    unsigned long switches;     /* реальные переключения контекста */
    unsigned long idle_waits;   /* сколько раз все задачи спали */
    unsigned int  created;      /* создано задач */
    unsigned int  finished;     /* завершено задач */
} rtos_stats_t;

void xTaskCreate(TaskFunction_t pxTaskCode, const char *pcName, unsigned short usStackDepth, void *pvParameters, unsigned int uxPriority, TaskHandle_t *pxCreatedTask);
void vTaskStartScheduler(void);
void taskYIELD(void);
void vTaskDelay(unsigned int xTicksToDelay);

/* Сбросить статистику и освободить слоты (только когда задач нет) */
void rtos_reset(void);
void rtos_get_stats(rtos_stats_t *stats);

#endif
