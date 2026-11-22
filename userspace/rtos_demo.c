#include <stdio.h>
#include <rtos.h>

void Task1(void *pvParameters) {
    (void)pvParameters;
    for(int i = 0; i < 5; i++) {
        printf("Task 1 is running... [%d/5]\n", i+1);
        vTaskDelay(100);
    }
    printf("Task 1 finished.\n");
}

void Task2(void *pvParameters) {
    (void)pvParameters;
    for(int i = 0; i < 5; i++) {
        printf("Task 2 is running... [%d/5]\n", i+1);
        vTaskDelay(50);
    }
    printf("Task 2 finished.\n");
}

int main() {
    printf("--- FreeRTOS-like Demo ---\n");
    printf("Creating Tasks...\n");
    
    xTaskCreate(Task1, "Task 1", 1024, NULL, 1, NULL);
    xTaskCreate(Task2, "Task 2", 1024, NULL, 1, NULL);
    
    printf("Starting Scheduler...\n");
    vTaskStartScheduler();
    
    printf("Scheduler exited.\n");
    return 0;
}
