#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#include "NuMicro.h"

/* 调度与时钟 */
#define configUSE_PREEMPTION					1
#define configUSE_TIME_SLICING					1
#define configCPU_CLOCK_HZ						SystemCoreClock
#define configTICK_RATE_HZ						1000
#define configMAX_PRIORITIES					5
#define configMINIMAL_STACK_SIZE				128
#define configMAX_TASK_NAME_LEN					16
#define configUSE_16_BIT_TICKS					0
#define configIDLE_SHOULD_YIELD					1
#define configUSE_TICKLESS_IDLE					0

/* 内存：使用 heap_4.c */
#define configSUPPORT_DYNAMIC_ALLOCATION		1
#define configSUPPORT_STATIC_ALLOCATION			1
#define configTOTAL_HEAP_SIZE					(32 * 1024)

/* 同步机制 */
#define configUSE_MUTEXES						1
#define configUSE_RECURSIVE_MUTEXES				1
#define configUSE_COUNTING_SEMAPHORES			1

/* 软件定时器 */
#define configUSE_TIMERS						1
#define configTIMER_TASK_PRIORITY				2
#define configTIMER_QUEUE_LENGTH				10
#define configTIMER_TASK_STACK_DEPTH			256

/* 调试检查 */
#define configUSE_IDLE_HOOK						0
#define configUSE_TICK_HOOK						0
#define configUSE_MALLOC_FAILED_HOOK			1
#define configCHECK_FOR_STACK_OVERFLOW			2

/* 启用需要的 API */
#define INCLUDE_vTaskDelay						1
#define INCLUDE_vTaskSuspend					1
#define INCLUDE_xTaskGetCurrentTaskHandle		1
#define INCLUDE_uxTaskGetStackHighWaterMark		1

/* M463 实现了 4 位中断优先级 */
#define configPRIO_BITS									__NVIC_PRIO_BITS
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY			15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY	5

#define configKERNEL_INTERRUPT_PRIORITY \
    (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))

#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
    (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))

/* 将 FreeRTOS 异常处理函数映射到启动文件中的名称 */
#define vPortSVCHandler                         SVC_Handler
#define xPortPendSVHandler                      PendSV_Handler
#define xPortSysTickHandler                     SysTick_Handler

#define configASSERT(x)                         \
    do {                                        \
        if ((x) == 0) {                         \
            __disable_irq();                    \
            for (;;) {}                         \
        }                                       \
    } while (0)

#endif