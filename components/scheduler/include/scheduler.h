/**
 * @file    scheduler.h
 * @brief   SmartKB 任务调度器 — 声明式配置表驱动的 FreeRTOS 任务管理
 * @author  hapever
 * @date    2026-05-30
 *
 * 命名规则（匈牙利命名法 + 驼峰）：
 *   stXxxTdf  — 结构体类型（st = struct, Tdf = typedef）
 *   emXxxTdf  — 枚举类型（em = enum, Tdf = typedef）
 *   vXxx()    — 返回 void 的函数
 *   pstXxx()  — 返回结构体指针的函数（pst = pointer to struct）
 *   pc/pfn/ul/uc/qh — 结构体成员前缀（见各字段注释）
 */

#ifndef SMARTKB_SCHEDULER_H
#define SMARTKB_SCHEDULER_H

#include "freertos/FreeRTOS.h"
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ====================================================================
 * 数据结构定义
 * ==================================================================== */

/**
 * @brief 单个任务的配置描述
 *
 * 对标 STM32 裸机的 task_t {funProc, runMs, lastrunMs}，
 * 增加了 FreeRTOS 必需的栈大小、优先级，以及硬件初始化函数。
 */
typedef struct {
    const char *pcName;         /**< 任务名称（pc = pointer to const char）          */
    void (*pfnTask)(void *);    /**< 任务函数指针（pfn = pointer to function）        */
    void (*pfnInit)(void);      /**< 硬件初始化函数指针，无需初始化则填 NULL            */
    uint32_t ulPeriodMs;        /**< 执行周期（ul = unsigned long，毫秒）              */
    uint32_t ulStackSize;       /**< 任务栈大小（字节），典型值 2048 / 4096 / 8192    */
    UBaseType_t ucPriority;     /**< FreeRTOS 优先级（uc = unsigned char），越大越高   */
} stSchedTaskCfgTdf;

/**
 * @brief 单个队列的配置描述
 *
 * 队列 = FreeRTOS 提供的线程安全管道，替代裸机全局变量传数据。
 */
typedef struct {
    uint32_t ulItemSize;        /**< 队列中每个元素的大小（字节）                      */
    uint32_t ulMaxItems;        /**< 队列最大容量（元素个数）                          */
    int      iTaskA;            /**< 生产者 task 在 taskTable[] 中的索引               */
    int      iTaskB;            /**< 消费者 task 在 taskTable[] 中的索引               */
} stSchedQueueCfgTdf;

/* ====================================================================
 * 公开 API
 *
 * 注意：stSchedCtxTdf 和 emSchedQueueIdTdf 定义在 config.h 中，
 * 因为它们是 SmartKB 项目专属的（队列名称/编号），不属于通用调度器。
 * ==================================================================== */

/**
 * @brief  初始化调度器
 * @param  pstTasks      任务配置表指针（pst = pointer to struct）
 * @param  ucTaskCount   任务数量
 * @param  pstQueues     队列配置表指针，无队列时传 NULL
 * @param  ucQueueCount  队列数量，无队列时传 0
 */
void vSchedInit(stSchedTaskCfgTdf *pstTasks, uint8_t ucTaskCount,
                stSchedQueueCfgTdf *pstQueues, uint8_t ucQueueCount);

/**
 * @brief  获取任务上下文指针（"篮子"）
 * @return stSchedCtxTdf *  上下文结构体指针（永不返回 NULL）
 */
stSchedCtxTdf *pstSchedGetCtx(void);

/**
 * @brief  启动调度器 — 一次性创建所有 FreeRTOS task
 *
 * 对标 STM32 裸机的 scheduler_run()，但只需调用一次。
 * STM32 在 while(1) 中反复轮询，此处一次性创建所有 task 后由 FreeRTOS 内核接管。
 */
void vSchedStart(void);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_SCHEDULER_H */
