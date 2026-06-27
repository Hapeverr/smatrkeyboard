/**
 * @file    keyboard_device.c
 * @brief   SmartKB 键盘矩阵扫描驱动实现 — 6×17 矩阵，逐行扫描
 *
 * === 扫描原理 ===
 *
 * 6 行输出（推挽） + 17 列输入（内部上拉），交叉点 = 按键。
 *
 *   正常（无按键）：行高 × 列上拉 → 列读到高电平
 *   按下：行拉低 × 按键导通 → 列被拽低 → 读到低电平
 *
 * 每轮逐行拉低，读 17 列，用 uint32_t bitmap 存储每行的列状态
 *（bit=1 表示该列读到低电平，即按键按下）。
 *
 * === 消抖策略 ===
 *
 * 5ms 扫描间隔已超过典型机械抖动（~2ms），下次扫描时电平已稳定。
 * 不逐键计数消抖，依赖扫描间隔自然滤除抖动。
 *
 * === 变化检测（XOR 三连） ===
 *
 * 事件驱动：只在按键状态变化时上报，无变化的键零开销跳过。
 *
 *   changed  = key_val ^ key_old     // 哪些键跟上次不一样
 *   pressed  = key_val & changed     // 变了 + 现在按着 = 刚按下
 *   released = (~key_val) & changed  // 变了 + 现在没按 = 刚松开
 *
 * === 数据流 ===
 *
 *   keyboard_scan()  →  pending[] + pending_cnt
 *   keyboard_get_events() →  memcpy 给调用方 → 清空 pending_cnt
 *
 * 调用方每次 scan 后调 get_events，返回 0 表示本轮无新事件。
 */

#include "keyboard_device.h"
#include "esp_log.h"
#include "esp_err.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include <assert.h>
#include <string.h>

static const char *TAG = "keyboard";

/* =========================================================================
 * 内部状态（文件级 static，仅本文件可见）
 * ========================================================================= */

/** 单次 scan 最大检出事件数，安全上限防止溢出 */
#define MAX_EVENTS_PER_SCAN  16

/**
 * @brief 本次扫描的 6×17 按键状态 bitmap。
 *
 * key_val[r] 的 bit c = 1 表示 (第 r 行, 第 c 列) 的按键当前被按下。
 * uint32_t → 每行最多表达 32 列，足够覆盖 17 列矩阵。
 * 位运算（|、&、^）同时算完整行 bitmap，每位独立互不干扰。
 */
static uint32_t key_val[ROW_NUM];

/**
 * @brief 上一轮扫描的 bitmap，与 key_val 异或检出变化。
 */
static uint32_t key_old[ROW_NUM];

/**
 * @brief 本轮检测到的按键事件暂存区（事件驱动）。
 *
 * 存的是"发生了变化的键"，而非全部矩阵状态。
 * 没有变化的键（一直按着 / 一直没按）不会出现在这里。
 */
static keyboard_event_t pending[MAX_EVENTS_PER_SCAN];

/**
 * @brief pending[] 中有效事件个数（同时也是下一个空闲槽位索引）。
 *
 * 生命周期：
 *   scan 开头 → 清零   │  每检测到一个事件 → +1
 *   get_events 调用后 → 清零（取走即清空）
 */
static uint8_t pending_cnt;

/* =========================================================================
 * GPIO 初始化
 * ========================================================================= */

void keyboard_init(void)
{
    /* -----------------------------------------------------------------
     * 行引脚 — 推挽输出
     *
     * 推挽输出能主动输出高/低电平，驱动能力强。
     * 外部即使接了上拉/下拉电阻，推挽也能"打赢"，硬件兼容性最好。
     * 初始化为高电平 = 不激活任何行，扫描时只拉低当前行。
     * ----------------------------------------------------------------- */
    gpio_num_t rows[ROW_NUM] = ROW_PINS;

    /* gpio_config_t：ESP-IDF 的 GPIO 配置结构体，等同于 STM32 GPIO_InitTypeDef。
     * .pin_bit_mask：64 位掩码（1ULL = unsigned long long 64-bit），
     *    bit N=1 → GPIO_NUM_N 被选中。用 64 位是因为 ESP32-S3 的 GPIO
     *    号可达 48，用普通 int（32 位）移位会溢出。
     * .intr_type = DISABLE：键盘轮询扫描，不需要 GPIO 中断。 */
    gpio_config_t row_cfg = {
        .pin_bit_mask = 0,                       // 先填 0，循环里用 |= 逐位拼入
        .mode         = GPIO_MODE_OUTPUT,        // 推挽输出
        .pull_up_en   = GPIO_PULLUP_DISABLE,     // 输出模式不需要上下拉
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,       // 轮询，不触发中断
    };

    /* 循环把 ROW_NUM 个引脚号拼入 pin_bit_mask，一次 gpio_config() 批量配完 */
    for (int i = 0; i < ROW_NUM; i++) {
        row_cfg.pin_bit_mask |= (1ULL << rows[i]);
    }
    /* ESP_ERROR_CHECK：执行配置；失败则打印错误并 abort 重启（fail-fast） */
    ESP_ERROR_CHECK(gpio_config(&row_cfg));

    /* 所有行初始化为高电平（不激活），扫描时只拉低当前行来探测 */
    for (int i = 0; i < ROW_NUM; i++) {
        ESP_ERROR_CHECK(gpio_set_level(rows[i], 1));
    }

    /* -----------------------------------------------------------------
     * 列引脚 — 输入 + 内部上拉
     *
     * 上拉电阻（~45kΩ 内部）确保无按键时列读到的确定是高电平（不悬空）。
     * 按键按下时行拉低把列拽下去 → 读到低电平 = 检测到按下。
     *
     * ⚠️ 如果队友在列线上接了外部下拉电阻，必须替换为 PULLDOWN_ENABLE，
     *    翻转扫描逻辑（按下时读到高电平）。
     * ----------------------------------------------------------------- */
    gpio_num_t cols[COL_NUM] = COL_PINS;

    gpio_config_t col_cfg = {
        .pin_bit_mask = 0,
        .mode         = GPIO_MODE_INPUT,         // 输入模式，只能读电平
        .pull_up_en   = GPIO_PULLUP_ENABLE,      // ★ 内部上拉：没按时读到高
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,       // 轮询，不触发中断
    };

    for (int i = 0; i < COL_NUM; i++) {
        col_cfg.pin_bit_mask |= (1ULL << cols[i]);
    }
    ESP_ERROR_CHECK(gpio_config(&col_cfg));

    /* 状态 bitmap 清零 — 上电初始状态：所有键未按下。
     * static 变量虽在 .bss 理论上自动归零，显式 memset 更安全。 */
    memset(key_val, 0, sizeof(key_val));
    memset(key_old, 0, sizeof(key_old));

    ESP_LOGI(TAG, "initialized (%d rows × %d cols)", ROW_NUM, COL_NUM);
}

/* =========================================================================
 * 矩阵扫描（app 层 task 每 5ms 调用一次）
 * ========================================================================= */

void keyboard_scan(void)
{
    /* rows/cols 是局部变量（init 里的同名变量已销毁，scan 需自己声明） */
    gpio_num_t rows[ROW_NUM] = ROW_PINS;
    gpio_num_t cols[COL_NUM] = COL_PINS;

    /* 清空上一轮的事件计数，本轮从头开始。pending[] 旧数据由 pending_cnt 保护，
     * 上层调用 get_events 时只看 pending_cnt 个有效条目，旧数据不会被读到。 */
    pending_cnt = 0;

    /* ===== Phase 1 — 逐行扫描读列 =====
     *
     * 每行依次拉低，读 COL_NUM 列，用 uint32_t bitmap 记录：
     *
     *   for c in 0..COL_NUM-1:
     *       if 列[c] == 低电平:     // 行拉低把列拽下去了 → 有人按
     *           key_val[r] |= (1<<c)  // 点亮 bit c（只改这一位，|= 不动别人）
     *
     * |= (1<<c)：把 bitmap 第 c 位置 1，其他位原封不动。
     * 如果用 = 赋值会覆盖掉前面扫到的列！
     */
    for (int r = 0; r < ROW_NUM; r++) {
        gpio_set_level(rows[r], 0);          // 拉低当前行（激活）
        esp_rom_delay_us(KEYBOARD_ROW_SETTLE_US);

        key_val[r] = 0;                      // 清空当前行 bitmap，逐列往里填
        for (int c = 0; c < COL_NUM; c++) {
            if (gpio_get_level(cols[c]) == 0) {
                key_val[r] |= (1UL << c);    // bit c = 1，表示 (r,c) 按下
            }
        }

        gpio_set_level(rows[r], 1);          // 恢复当前行为高电平（释放）
    }

    /* ===== Phase 2 — XOR 变化检测 =====
     *
     * 用当前 bitmap 与上次 bitmap 做 XOR，只检出"有变化"的键。
     * 三连公式（每行 bitmap 一次性并行计算，每一位独立）：
     *
     *   changed  = key_val ^ key_old        // 异或：bit 不一样 = 1（有变化）
     *   pressed  = key_val & changed        // 现在按着 + 有变化 = 刚按下
     *   released = (~key_val) & changed     // 现在没按 + 有变化 = 刚松开
     *
     * 不变的情况（key_val=key_old → changed=0）→ pressed/released 都是 0，
     * 内层循环跳过，零开销。
     *
     * 注意：~key_val 是"按位取反"，bit=1→0, bit=0→1。
     * released = (现在 0) & (变了 1) = 刚才按着、现在松了。
     */
    bool event_overflow = false;

    for (int r = 0; r < ROW_NUM; r++) {
        uint32_t changed  = key_val[r] ^ key_old[r];       // 发生变化的列
        uint32_t pressed  = key_val[r] & changed;           // 刚按下 (key_down)
        uint32_t released = (~key_val[r]) & changed;        // 刚松开 (key_up)

        /* 逐列检查 pressed/released，匹配的填入 pending[] */
        for (int c = 0; c < COL_NUM; c++) {
            /* & (1<<c)：从 bitmap 里只取第 c 位，非 0 = 该位有效。
             * 这和 Phase 1 的 |= (1<<c) 是对称操作：写时 |=，读时 &。 */
            if (pressed & (1UL << c)) {
                if (pending_cnt >= MAX_EVENTS_PER_SCAN) {
                    event_overflow = true;
                    break;
                }
                pending[pending_cnt].row     = r;
                pending[pending_cnt].col     = c;
                pending[pending_cnt].pressed = true;       // key_down
                pending_cnt++;
            } else if (released & (1UL << c)) {
                if (pending_cnt >= MAX_EVENTS_PER_SCAN) {
                    event_overflow = true;
                    break;
                }
                pending[pending_cnt].row     = r;
                pending[pending_cnt].col     = c;
                pending[pending_cnt].pressed = false;      // key_up
                pending_cnt++;
            }
        }

        /* 本轮 bitmap 存档为"上一轮"，下轮扫描对比用 */
        key_old[r] = key_val[r];
    }

    if (event_overflow) {
        ESP_LOGW(TAG, "event buffer full, some key changes were dropped");
    }
}

/* =========================================================================
 * 事件获取（在 keyboard_scan() 之后调用）
 * ========================================================================= */

uint8_t keyboard_get_events(keyboard_event_t *events, uint8_t max_events)
{
    assert(events != NULL || max_events == 0);

    /* 取 pending_cnt 和 max_events 的较小值，防止调用方给的缓冲区太小而越界 */
    uint8_t n = (pending_cnt < max_events) ? pending_cnt : max_events;

    /* 从内部缓冲 pending[] 拷 n 个事件到调用方提供的 events[] 数组 */
    if (n > 0) {
        memcpy(events, pending, n * sizeof(keyboard_event_t));
    }

    /* 取走即清空，下一轮 scan 从头填 */
    pending_cnt = 0;

    /* 返回实际事件数；返回 0 表示本轮无事发生 */
    return n;
}
