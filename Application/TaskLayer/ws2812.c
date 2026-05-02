#include "ws2812.h"
#include "tim.h"
#include <string.h>

uint16_t buffer1[GROUP1_BUF_SIZE];
uint16_t buffer2[GROUP23_BUF_SIZE];

typedef enum
{
    BLINK_TARGET_G1 = 0,
    BLINK_TARGET_G23,
    BLINK_TARGET_G2,
    BLINK_TARGET_G3,
} blink_target_t;

typedef struct
{
    uint16_t start;
    uint16_t end;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t freq;
    uint32_t last_tick;
    uint8_t is_light;
    uint8_t enable;
    blink_target_t target;
} blink_state_t;

static blink_state_t blink1_state = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, BLINK_TARGET_G1};
static blink_state_t blink23_state = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, BLINK_TARGET_G23};
static blink_state_t blink2_state = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, BLINK_TARGET_G2};
static blink_state_t blink3_state = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, BLINK_TARGET_G3};

static volatile uint8_t dma_busy1 = 0u;
static volatile uint8_t dma_busy2 = 0u;
static uint8_t ws2812_inited = 0u;
static uint8_t step2_finish_mode = 0u;

static void ws2812_reset_tail(uint16_t *buffer, uint16_t led_total)
{
    uint32_t start = (uint32_t)led_total * WS2812_BITS_PER_LED;
    uint32_t end = start + WS2812_RESET_SLOTS;
    uint32_t i;

    for (i = start; i < end; i++)
    {
        buffer[i] = 0u;
    }
}

void WS2812_Set_Color(uint16_t *buffer, uint16_t led_idx, uint16_t led_total,
                      uint8_t r, uint8_t g, uint8_t b)
{
    uint32_t buf_idx;
    uint8_t i;

    if ((buffer == NULL) || (led_idx >= led_total))
    {
        return;
    }

    buf_idx = (uint32_t)led_idx * WS2812_BITS_PER_LED;

    for (i = 0u; i < 8u; i++)
    {
        buffer[buf_idx + i] = ((g & (0x80u >> i)) != 0u) ? WS1 : WS0;
        buffer[buf_idx + 8u + i] = ((r & (0x80u >> i)) != 0u) ? WS1 : WS0;
        buffer[buf_idx + 16u + i] = ((b & (0x80u >> i)) != 0u) ? WS1 : WS0;
    }
}

static void ws2812_refresh_start1(void)
{
    HAL_StatusTypeDef ret;

    if (dma_busy1)
    {
        return;
    }

    dma_busy1 = 1u;
    ret = HAL_TIM_PWM_Start_DMA(&htim1, TIM_CHANNEL_1, (uint32_t *)buffer1, GROUP1_BUF_SIZE);
    if (ret != HAL_OK)
    {
        dma_busy1 = 0u;
    }
}

static void ws2812_refresh_start2(void)
{
    HAL_StatusTypeDef ret;

    if (dma_busy2)
    {
        return;
    }

    dma_busy2 = 1u;
    ret = HAL_TIM_PWM_Start_DMA(&htim8, TIM_CHANNEL_1, (uint32_t *)buffer2, GROUP23_BUF_SIZE);
    if (ret != HAL_OK)
    {
        dma_busy2 = 0u;
    }
}

void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *htim)
{
    if (htim == &htim1)
    {
        HAL_TIM_PWM_Stop_DMA(&htim1, TIM_CHANNEL_1);
        dma_busy1 = 0u;
    }
    else if (htim == &htim8)
    {
        HAL_TIM_PWM_Stop_DMA(&htim8, TIM_CHANNEL_1);
        dma_busy2 = 0u;
    }
}

static void set_range_color(uint16_t *buffer, uint16_t total,
                            uint16_t start, uint16_t end,
                            uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t i;

    if ((buffer == NULL) || (total == 0u) || (start >= total))
    {
        return;
    }

    if (end >= total)
    {
        end = (uint16_t)(total - 1u);
    }

    if (start > end)
    {
        return;
    }

    for (i = start; i <= end; i++)
    {
        WS2812_Set_Color(buffer, i, total, r, g, b);
    }
}

void ws2812_refresh1(void)
{
    if (!ws2812_inited)
    {
        return;
    }
    ws2812_refresh_start1();
}

void ws2812_refresh2(void)
{
    if (!ws2812_inited)
    {
        return;
    }
    ws2812_refresh_start2();
}

void ws2812_init(void)
{
    uint32_t now = osKernelGetTickCount();

    memset(buffer1, 0, sizeof(buffer1));
    memset(buffer2, 0, sizeof(buffer2));

    ws2812_reset_tail(buffer1, LED_NUM1);
    ws2812_reset_tail(buffer2, LED_NUM2);

    blink1_state.last_tick = now;
    blink23_state.last_tick = now;
    blink2_state.last_tick = now;
    blink3_state.last_tick = now;

    ws2812_inited = 1u;
    WS2812_Clear_Blink_State();
    ws2812_refresh1();
    ws2812_refresh2();
}

void TurnOff1(uint16_t start, uint16_t end)
{
    if (!ws2812_inited)
    {
        ws2812_init();
    }

    set_range_color(buffer1, LED_NUM1, start, end, 0u, 0u, 0u);
    ws2812_refresh1();
}

void TurnOff2(uint16_t start, uint16_t end)
{
    if (!ws2812_inited)
    {
        ws2812_init();
    }

    set_range_color(buffer2, LED_NUM2, start, end, 0u, 0u, 0u);
    ws2812_refresh2();
}

static void apply_blink_state(const blink_state_t *st)
{
    uint8_t r = st->is_light ? st->r : 0u;
    uint8_t g = st->is_light ? st->g : 0u;
    uint8_t b = st->is_light ? st->b : 0u;

    switch (st->target)
    {
        case BLINK_TARGET_G1:
            set_range_color(buffer1, LED_NUM1, st->start, st->end, r, g, b);
            ws2812_refresh1();
            break;

        case BLINK_TARGET_G23:
            set_range_color(buffer2, LED_NUM2, st->start, st->end, r, g, b);
            ws2812_refresh2();
            break;

        case BLINK_TARGET_G2:
            set_range_color(buffer2, LED_NUM2, 0u, (uint16_t)(GROUP2_TOTAL - 1u), r, g, b);
            ws2812_refresh2();
            break;

        case BLINK_TARGET_G3:
            set_range_color(buffer2, LED_NUM2, (uint16_t)GROUP2_TOTAL, (uint16_t)(GROUP23_TOTAL - 1u), r, g, b);
            ws2812_refresh2();
            break;

        default:
            break;
    }
}

static void set_blink_range(blink_state_t *st,
                            blink_target_t target,
                            uint16_t start,
                            uint16_t end,
                            uint16_t total,
                            uint8_t r,
                            uint8_t g,
                            uint8_t b,
                            uint8_t freq,
                            uint8_t enable)
{
    uint32_t now;

    if (!ws2812_inited)
    {
        ws2812_init();
    }

    if (start >= total)
    {
        start = 0u;
    }
    if (end >= total)
    {
        end = (uint16_t)(total - 1u);
    }
    if (start > end)
    {
        start = 0u;
        end = (uint16_t)(total - 1u);
    }

    now = osKernelGetTickCount();

    st->target = target;
    st->start = start;
    st->end = end;
    st->r = r;
    st->g = g;
    st->b = b;
    st->freq = freq;
    st->last_tick = now;
    st->is_light = 1u;
    st->enable = enable;

    apply_blink_state(st);
}

void SetLEDSoftBlink1(uint16_t i, uint16_t j,
                      uint8_t r, uint8_t g, uint8_t b, uint8_t freq)
{
    set_blink_range(&blink1_state, BLINK_TARGET_G1, i, j, LED_NUM1, r, g, b, freq,
                    (freq > 0u) ? BLINK_ENABLE : BLINK_DISABLE);
}

void SetLEDSoftBlink2(uint16_t i, uint16_t j,
                      uint8_t r, uint8_t g, uint8_t b, uint8_t freq)
{
    set_blink_range(&blink23_state, BLINK_TARGET_G23, i, j, LED_NUM2, r, g, b, freq,
                    (freq > 0u) ? BLINK_ENABLE : BLINK_DISABLE);
}

void WS2812_Set_Group23_Soft_Blink(uint8_t group_id,
                                   uint8_t r, uint8_t g, uint8_t b,
                                   uint8_t hz, uint8_t blink_enable)
{
    if (group_id == 2u)
    {
        set_blink_range(&blink2_state, BLINK_TARGET_G2, 0u, (uint16_t)(GROUP2_TOTAL - 1u), LED_NUM2,
                        r, g, b, hz, blink_enable);
    }
    else if (group_id == 3u)
    {
        set_blink_range(&blink3_state, BLINK_TARGET_G3, (uint16_t)GROUP2_TOTAL, (uint16_t)(GROUP23_TOTAL - 1u), LED_NUM2,
                        r, g, b, hz, blink_enable);
    }
}

void WS2812_Set_Step2_Finish(uint8_t enable)
{
    step2_finish_mode = enable ? 1u : 0u;
    if (step2_finish_mode == 0u)
    {
        blink2_state.enable = 0u;
        blink3_state.enable = 0u;
    }
}

void WS2812_Clear_Blink_State(void)
{
    blink1_state.enable = 0u;
    blink23_state.enable = 0u;
    blink2_state.enable = 0u;
    blink3_state.enable = 0u;

    blink1_state.freq = 0u;
    blink23_state.freq = 0u;
    blink2_state.freq = 0u;
    blink3_state.freq = 0u;

    blink1_state.is_light = 1u;
    blink23_state.is_light = 1u;
    blink2_state.is_light = 1u;
    blink3_state.is_light = 1u;

    step2_finish_mode = 0u;
}

static void blink_process_one(blink_state_t *st, uint32_t now)
{
    uint32_t interval;

    if ((st->enable == 0u) || (st->freq == 0u) || (st->start > st->end))
    {
        return;
    }

    interval = (1000u / st->freq) / 2u;
    if ((uint32_t)(now - st->last_tick) >= interval)
    {
        st->is_light = (uint8_t)(!st->is_light);
        st->last_tick = now;
        apply_blink_state(st);
    }
}

void WS2812_SoftBlink_Process(void)
{
    uint32_t now;

    if (!ws2812_inited)
    {
        return;
    }

    now = osKernelGetTickCount();

    blink_process_one(&blink1_state, now);

    if (step2_finish_mode)
    {
        if ((blink2_state.enable != 0u) &&
            (blink3_state.enable != 0u) &&
            (blink2_state.freq != 0u) &&
            (blink2_state.freq == blink3_state.freq))
        {
            uint32_t interval = (1000u / blink2_state.freq) / 2u;

            /* 同频时强制同步：先对齐当前亮灭相位 */
            if (blink3_state.is_light != blink2_state.is_light)
            {
                blink3_state.is_light = blink2_state.is_light;
                apply_blink_state(&blink3_state);
            }

            if ((uint32_t)(now - blink2_state.last_tick) >= interval)
            {
                uint8_t next_light = (uint8_t)(!blink2_state.is_light);
                blink2_state.is_light = next_light;
                blink3_state.is_light = next_light;
                blink2_state.last_tick = now;
                blink3_state.last_tick = now;
                apply_blink_state(&blink2_state);
                apply_blink_state(&blink3_state);
            }
        }
        else
        {
            blink_process_one(&blink2_state, now);
            blink_process_one(&blink3_state, now);
        }
    }
    else
    {
        blink_process_one(&blink23_state, now);
    }
}
