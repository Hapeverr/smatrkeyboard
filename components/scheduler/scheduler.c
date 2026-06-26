/**
 * @file    scheduler.c
 * @brief   SmartKB 任务调度器实现
 * @author  hapever
 * @date    2026-05-30
 */

#include "scheduler.h"
#include "esp_log.h"
#include "esp_err.h"
#include "i2c_bus.h"
#include <assert.h>

static const char *TAG = "scheduler";

/* ---- 调度器内部状态（static = 仅本文件可见） ---- */

static stSchedTaskCfgTdf  *s_pstTasks;
static uint8_t             s_ucTaskCount;
static stSchedQueueCfgTdf *s_pstQueues;
static uint8_t             s_ucQueueCount;
static stSchedCtxTdf       s_stCtx;

/* ====================================================================
 * 公开 API 实现
 * ==================================================================== */

void vSchedInit(stSchedTaskCfgTdf *pstTasks, uint8_t ucTaskCount,
                stSchedQueueCfgTdf *pstQueues, uint8_t ucQueueCount)
{
    assert(pstTasks && ucTaskCount > 0);
    assert((pstQueues != NULL) || (ucQueueCount == 0));
    assert(ucQueueCount <= SchedQueueMax);

    /* ---- 保存配置 ---- */
    s_pstTasks      = pstTasks;
    s_ucTaskCount   = ucTaskCount;
    s_pstQueues     = pstQueues;
    s_ucQueueCount  = ucQueueCount;

    ESP_ERROR_CHECK(i2c_bus_init());

    /* ================================================================
     * Phase 1: 创建所有 Queue
     *
     * queue_slots[] = "枚举值 → s_stCtx 字段地址"的映射表
     * ================================================================ */
    QueueHandle_t *queueSlots[] = {
        [SchedQueueKbdStats]    = &s_stCtx.qhKeyboardStats,
        [SchedQueueKbdHid]      = &s_stCtx.qhKeyboardHid,
        [SchedQueueKbdDisplay]  = &s_stCtx.qhKeyboardDisplay,
        [SchedQueuePoseDisplay] = &s_stCtx.qhPoseDisplay,
        [SchedQueueWifiDisplay] = &s_stCtx.qhWifiDisplay,
        [SchedQueueBuzzerCommand] = &s_stCtx.qhBuzzerCommand,
        [SchedQueueRgbCommand] = &s_stCtx.qhRgbCommand,
        [SchedQueueCfgCommand] = &s_stCtx.qhCfgCommand,
        [SchedQueueAiTranslate] = &s_stCtx.qhAiTranslate,
    };

    assert(sizeof(queueSlots) / sizeof(queueSlots[0]) == SchedQueueMax);

    for (uint8_t i = 0; i < s_ucQueueCount; i++)
    {
        assert(queueSlots[i] != NULL);
        assert(s_pstQueues[i].ulMaxItems > 0);
        assert(s_pstQueues[i].ulItemSize > 0);

        QueueHandle_t qh = xQueueCreate(s_pstQueues[i].ulMaxItems,
                                        s_pstQueues[i].ulItemSize);
        if (qh == NULL) {
            ESP_LOGE(TAG, "queue[%d] create failed (%"PRIu32" x %"PRIu32" bytes)",
                     i, s_pstQueues[i].ulMaxItems, s_pstQueues[i].ulItemSize);
            assert(qh != NULL);
        }

        *queueSlots[i] = qh;
        ESP_LOGI(TAG, "queue[%d] created (%"PRIu32" x %"PRIu32" bytes)",
                 i, s_pstQueues[i].ulMaxItems, s_pstQueues[i].ulItemSize);
    }

    /* ================================================================
     * Phase 2: 按表顺序调用所有硬件初始化函数
     * ================================================================ */
    for (uint8_t i = 0; i < s_ucTaskCount; i++) 
    {
        assert(s_pstTasks[i].pcName != NULL);

        if (s_pstTasks[i].pfnInit) 
        {
            ESP_LOGI(TAG, "init: %s", s_pstTasks[i].pcName);
            s_pstTasks[i].pfnInit();
        }
    }
}

stSchedCtxTdf *pstSchedGetCtx(void)
{
    return &s_stCtx;
}

void vSchedStart(void)
{
    for (uint8_t i = 0; i < s_ucTaskCount; i++) {
        assert(s_pstTasks[i].pcName != NULL);
        assert(s_pstTasks[i].pfnTask != NULL);
        assert(s_pstTasks[i].ulStackSize > 0);

        ESP_LOGI(TAG, "create task: %s (prio %d, stack %"PRIu32")",
                 s_pstTasks[i].pcName, (int)s_pstTasks[i].ucPriority,
                 s_pstTasks[i].ulStackSize);
        BaseType_t ret = xTaskCreate(s_pstTasks[i].pfnTask,
                                     s_pstTasks[i].pcName,
                                     s_pstTasks[i].ulStackSize,
                                     (void *)&s_stCtx,
                                     s_pstTasks[i].ucPriority,
                                     NULL);
        if (ret != pdPASS) {
            ESP_LOGE(TAG, "task create failed: %s (ret %ld)",
                     s_pstTasks[i].pcName, (long)ret);
            assert(ret == pdPASS);
        }
    }
    ESP_LOGI(TAG, "%d tasks running", s_ucTaskCount);
}
