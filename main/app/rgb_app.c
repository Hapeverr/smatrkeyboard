#include "rgb_app.h"
#include "fn_actions.h"

static const char *TAG = "rgb";

typedef struct {
    rgb_command_t cmd;
    bool active;
    uint32_t elapsed_ms;
    uint32_t phase_ms;
    bool blink_on;
} rgb_effect_state_t;

static uint32_t clamp_period(uint32_t period_ms)
{
    return period_ms == 0 ? RGB_DEFAULT_EFFECT_PERIOD_MS : period_ms;
}

static bool effect_expired(const rgb_effect_state_t *state)
{
    return state->cmd.duration_ms > 0 && state->elapsed_ms >= state->cmd.duration_ms;
}

static void apply_solid(const rgb_command_t *cmd)
{
    (void)rgb_set_brightness(cmd->brightness);
    (void)rgb_set_color(cmd->color);
}

static void apply_off(void)
{
    (void)rgb_off();
}

static void start_effect(rgb_effect_state_t *state, const rgb_command_t *cmd)
{
    state->cmd = *cmd;
    state->active = true;
    state->elapsed_ms = 0;
    state->phase_ms = 0;
    state->blink_on = true;

    switch (cmd->effect) {
    case RGB_EFFECT_OFF:
        apply_off();
        state->active = false;
        break;
    case RGB_EFFECT_SOLID:
        apply_solid(cmd);
        state->active = false;
        break;
    case RGB_EFFECT_BLINK:
        apply_solid(cmd);
        break;
    case RGB_EFFECT_BREATH:
        apply_off();
        break;
    default:
        ESP_LOGW(TAG, "unknown effect: %d", (int)cmd->effect);
        apply_off();
        state->active = false;
        break;
    }
}

static void tick_blink(rgb_effect_state_t *state)
{
    const uint32_t period_ms = clamp_period(state->cmd.period_ms);
    const uint32_t half_period_ms = period_ms / 2U;
    const uint32_t toggle_ms = half_period_ms == 0 ? 1U : half_period_ms;

    state->phase_ms += RGB_TASK_TICK_MS;
    if (state->phase_ms < toggle_ms) {
        return;
    }

    state->phase_ms = 0;
    state->blink_on = !state->blink_on;
    if (state->blink_on) {
        apply_solid(&state->cmd);
    } else {
        apply_off();
    }
}

static void tick_breath(rgb_effect_state_t *state)
{
    const uint32_t period_ms = clamp_period(state->cmd.period_ms);
    const uint32_t phase = state->elapsed_ms % period_ms;
    const uint32_t half_period_ms = period_ms / 2U;
    uint8_t level;

    if (half_period_ms == 0) {
        level = state->cmd.brightness;
    } else if (phase < half_period_ms) {
        level = (uint8_t)(((uint32_t)state->cmd.brightness * phase) / half_period_ms);
    } else {
        level = (uint8_t)(((uint32_t)state->cmd.brightness *
                          (period_ms - phase)) / half_period_ms);
    }

    (void)rgb_set_brightness(level);
    (void)rgb_set_color(state->cmd.color);
}

static void tick_effect(rgb_effect_state_t *state)
{
    if (!state->active) {
        return;
    }

    state->elapsed_ms += RGB_TASK_TICK_MS;

    if (effect_expired(state)) {
        apply_off();
        state->active = false;
        return;
    }

    switch (state->cmd.effect) {
    case RGB_EFFECT_BLINK:
        tick_blink(state);
        break;
    case RGB_EFFECT_BREATH:
        tick_breath(state);
        break;
    default:
        state->active = false;
        break;
    }
}

bool rgb_send_command(QueueHandle_t qhRgbCommand,
                      const rgb_command_t *cmd,
                      TickType_t ticks_to_wait)
{
    if (qhRgbCommand == NULL || cmd == NULL) {
        return false;
    }

    return xQueueSend(qhRgbCommand, cmd, ticks_to_wait) == pdPASS;
}

void task_rgb(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    /* 从 NVS 恢复上次保存的 RGB 状态 */
    fn_actions_restore_rgb(ctx);

    rgb_command_t cmd;
    rgb_effect_state_t state = {0};

    while (1) {
        if (ctx->qhRgbCommand == NULL) {
            vTaskDelay(pdMS_TO_TICKS(RGB_TASK_TICK_MS));
            continue;
        }

        if (xQueueReceive(ctx->qhRgbCommand, &cmd,
                          pdMS_TO_TICKS(RGB_TASK_TICK_MS)) == pdTRUE) {
            start_effect(&state, &cmd);
        }

        tick_effect(&state);
    }
}
