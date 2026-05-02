#include "led_control.h"
#include "code_sensor.h"
#include "cmsis_os.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdlib.h>

/* 在 control_task.c 中更新：angle = angle_raw * 360 / 4096 */
extern float angle;

/* 状态机与灯效状态控制变量 */
static uint8_t random_column = 0;
static uint8_t first_enter = 1;          /* 步骤5首次进入标志 */
static uint8_t current_flow_column = 0;  /* 流水灯当前列 */
static uint8_t prev_flow_column = 0;     /* 流水灯上一列 */
static uint32_t flow_last_tick = 0;      /* 流水灯上次更新时间戳 */

/* ========== 记录上一次状态 ========== */
static LED_State_TypeDef last_led_state = (LED_State_TypeDef)0xFF;

/* ========== 各闪烁状态首次进入标志 ========== */
static uint8_t blink_state3_first = 1;
static uint8_t blink_state4_first = 1;
static uint8_t blink_state5_first = 1;
static uint8_t blink_state6_first = 1;
static uint8_t blink_state9_first = 1;

/* ========== 步骤5自动完成标志（状态7->状态8） ========== */
static uint8_t is_step5_finish = 0;
static uint8_t step5_fail_request = 0;
static uint8_t led_ctrl_inited = 0;

static uint8_t clamp_team_color(uint8_t team_color)
{
    return (team_color != 0u) ? 1u : 0u;
}

static void set_group23_team_solid(uint8_t team_color)
{
    if (clamp_team_color(team_color))
    {
        SetLEDSoftBlink2(0, (uint16_t)(GROUP23_TOTAL - 1u), TEAM_RED_R, TEAM_RED_G, TEAM_RED_B, 0);
    }
    else
    {
        SetLEDSoftBlink2(0, (uint16_t)(GROUP23_TOTAL - 1u), TEAM_BLUE_R, TEAM_BLUE_G, TEAM_BLUE_B, 0);
    }
}

/**
 * @brief  清空LED状态：重置首入标志、计时与流水灯状态
 */
void LED_Control_ClearAllState(void)
{
     /* 1. 重置状态控制变量 */
    first_enter = 1;
    current_flow_column = 0;
    prev_flow_column = 0;
    flow_last_tick = osKernelGetTickCount();

    /* 2. 重置所有闪烁首次标志 */
    blink_state3_first = 1;
    blink_state4_first = 1;
    blink_state5_first = 1;
    blink_state6_first = 1;
    blink_state9_first = 1;
    is_step5_finish = 0;
    step5_fail_request = 0;

    /* 3. 清理 WS2812 底层闪烁状态 */
    WS2812_Clear_Blink_State();

    /* 4. 硬件输出复位 */
    TurnOff1(0, (uint16_t)(GROUP1_TOTAL - 1u));
    TurnOff2(0, (uint16_t)(GROUP23_TOTAL - 1u));
    WS2812_Set_Step2_Finish(0);

    /* 5. 刷新随机种子 */
    srand((unsigned int)HAL_GetTick());
}

/**
 * @brief  LED控制模块初始化
 */
void LED_Control_Init(void)
{
    ws2812_init();
    LED_Control_ClearAllState();
    flow_last_tick = osKernelGetTickCount();
    led_ctrl_inited = 1u;
}

void LED_Control_ForceResetAll(void)
{
    if (!led_ctrl_inited)
    {
        LED_Control_Init();
    }

    last_led_state = (LED_State_TypeDef)0xFF;
    LED_Control_ClearAllState();
}

uint8_t LED_Control_PopStep5Failure(void)
{
    uint8_t fail = step5_fail_request;

    step5_fail_request = 0;
    return fail;
}

/**
 * @brief  角度值转换为列号
 */
uint8_t LED_Control_AngleToColumn(void)
{
    float column_float = (angle - 90.0f) / 5.0f;
    uint8_t column = (uint8_t)column_float;

    if (column == GROUP1_COLUMNS / 2) {
        column = 255;
    } else if (column > GROUP1_COLUMNS / 2) {
        column -= 1;
    }
    column = (column >= GROUP1_COLUMNS) ? 255 : column;
    return column;
}

uint8_t random_col = 0;
/* 静态变量：保存 PRNG 内部状态 */
static uint32_t led_random_state = 0;

/**
 * @brief  初始化随机种子（建议在 main 或系统启动时调用一次）
 * @note   混合编译时/运行时可用熵源：芯片唯一ID、系统 tick、可选角度值
 */
static void LED_Random_Init(void)
{
    uint32_t seed = 0;

    /* 1. 芯片唯一 ID（需根据具体 MCU 修改地址） */
    /* 例如 STM32 的 UID 基址 0x1FFF7A10 或 0x1FF0F420，取前 4 字节 */
    #if defined(STM32F4) || defined(STM32F7)
    seed ^= *(uint32_t *)0x1FFF7A10;
    #elif defined(STM32L4) || defined(STM32G0)
    seed ^= *(uint32_t *)0x1FFF7590;
    #else
    /* 无 UID 时用地址随机化（编译器每次链接可能不同） */
    seed ^= (uint32_t)&led_random_state;
    #endif

    /* 2. 系统启动后的时钟节拍 */
    seed ^= (uint32_t)osKernelGetTickCount();

    /* 3. 尝试加入一次角度值（若有效） */
    if (code1.rx_info != NULL) {
        seed ^= (uint32_t)code1.rx_info->angle_raw;
    }

    /* 避免种子为 0 */
    if (seed == 0) {
        seed = 0xDEADBEEF;
    }

    led_random_state = seed;
}

/**
 * @brief  生成随机列号（0 ~ GROUP1_COLUMNS-1）
 * @retval uint8_t 随机列索引
 */
static uint8_t LED_Control_RandomColumn(void)
{
    uint32_t rnd;
    uint32_t limit;
    uint8_t col;

    /* 首次调用时自动初始化 */
    if (led_random_state == 0) {
        LED_Random_Init();
    }

    /* ----- 每次调用都混合新鲜熵（改善短时重复性）----- */
    led_random_state ^= (uint32_t)osKernelGetTickCount();
    if (code1.rx_info != NULL) {
        led_random_state ^= (uint32_t)code1.rx_info->angle_raw;
    }
    /* 搅拌一下，避免单纯异或带来的规律 */
    led_random_state = (led_random_state << 13) | (led_random_state >> 19);

    /* ----- Xorshift32 核心算法 ----- */
    rnd = led_random_state;
    rnd ^= rnd << 13;
    rnd ^= rnd >> 17;
    rnd ^= rnd << 5;
    led_random_state = rnd;

    /* ----- 消除模偏差（当 GROUP1_COLUMNS 不是 2 的幂时）----- */
    limit = UINT32_MAX - (UINT32_MAX % GROUP1_COLUMNS);
    do {
        rnd = led_random_state;
        rnd ^= rnd << 13;
        rnd ^= rnd >> 17;
        rnd ^= rnd << 5;
        led_random_state = rnd;
    } while (rnd >= limit);

    col = (uint8_t)(rnd % GROUP1_COLUMNS);
    return col;
}

/**
 * @brief  状态1：比赛进行中，未进入装配流程
 */
static void LED_State_MatchRunning_NoAssembly(uint8_t team_color)
{
    /* 第一组全灭 */
    TurnOff1(0, (uint16_t)(GROUP1_TOTAL - 1u));

    /* 第二/三组常亮队伍色 */
    set_group23_team_solid(team_color);
}

/**
 * @brief  状态2：比赛进行中，已选难度，机械臂未到位（流水灯）
 */
static void LED_State_MatchRunning_SelectedNotMoved(uint8_t team_color)
{
    uint32_t now = osKernelGetTickCount();

    if ((uint32_t)(now - flow_last_tick) >= 200u)
    {
        uint8_t current_col;
        uint8_t prev_col;
        uint16_t prev_start;
        uint16_t prev_end;
        uint16_t curr_start;
        uint16_t curr_end;
        uint16_t j;

        flow_last_tick = now;

        taskENTER_CRITICAL();

        current_col = current_flow_column;
        prev_col = prev_flow_column;

        prev_start = (uint16_t)(prev_col * GROUP1_LEDS_PER_COLUMN);
        prev_end = (uint16_t)(prev_start + GROUP1_LEDS_PER_COLUMN - 1u);
        for (j = prev_start; j <= prev_end; j++)
        {
            WS2812_Set_Color(buffer1, j, GROUP1_TOTAL, 0, 0, 0);
        }

        curr_start = (uint16_t)(current_col * GROUP1_LEDS_PER_COLUMN);
        curr_end = (uint16_t)(curr_start + GROUP1_LEDS_PER_COLUMN - 1u);
        for (j = curr_start; j <= curr_end; j++)
        {
            WS2812_Set_Color(buffer1, j, GROUP1_TOTAL, 255, 255, 255);
        }

        prev_flow_column = current_col;
        current_flow_column = (uint8_t)((current_col + 1u) % GROUP1_COLUMNS);

        taskEXIT_CRITICAL();

        ws2812_refresh1();
    }

    set_group23_team_solid(team_color);
}

/**
 * @brief  状态3：比赛进行中，已选难度，机械臂到位（白闪）
 */
static void LED_State_MatchRunning_SelectedMoved(uint8_t team_color)
{
    if (blink_state3_first)
    {
        blink_state3_first = 0;
        SetLEDSoftBlink1(0, (uint16_t)(GROUP1_TOTAL - 1u), COLOR_WHITE_R, COLOR_WHITE_G, COLOR_WHITE_B, 1);

        if (clamp_team_color(team_color))
        {
            SetLEDSoftBlink2(0, (uint16_t)(GROUP23_TOTAL - 1u), TEAM_RED_R, TEAM_RED_G, TEAM_RED_B, 1);
        }
        else
        {
            SetLEDSoftBlink2(0, (uint16_t)(GROUP23_TOTAL - 1u), TEAM_BLUE_R, TEAM_BLUE_G, TEAM_BLUE_B, 1);
        }
    }
}

/**
 * @brief  状态4：步骤2完成，提示闪烁
 */
static void LED_State_Step2_Finish(uint8_t team_color)
{
    if (blink_state4_first)
    {
        blink_state4_first = 0;
        SetLEDSoftBlink1(0, (uint16_t)(GROUP1_TOTAL - 1u), COLOR_WHITE_R, COLOR_WHITE_G, COLOR_WHITE_B, 1);
        WS2812_Set_Step2_Finish(1);

        if (clamp_team_color(team_color))
        {
            WS2812_Set_Group23_Soft_Blink(2, TEAM_RED_R, TEAM_RED_G, TEAM_RED_B, 1, BLINK_ENABLE);
            WS2812_Set_Group23_Soft_Blink(3, TEAM_RED_R, TEAM_RED_G, TEAM_RED_B, 3, BLINK_ENABLE);
        }
        else
        {
            WS2812_Set_Group23_Soft_Blink(2, TEAM_BLUE_R, TEAM_BLUE_G, TEAM_BLUE_B, 1, BLINK_ENABLE);
            WS2812_Set_Group23_Soft_Blink(3, TEAM_BLUE_R, TEAM_BLUE_G, TEAM_BLUE_B, 3, BLINK_ENABLE);
        }
    }
}

/**
 * @brief  状态5：步骤3完成，提示闪烁
 */
static void LED_State_Step3_Finish(uint8_t team_color)
{
    if (blink_state5_first)
    {
        blink_state5_first = 0;
        SetLEDSoftBlink1(0, (uint16_t)(GROUP1_TOTAL - 1u), COLOR_WHITE_R, COLOR_WHITE_G, COLOR_WHITE_B, 1);

        if (clamp_team_color(team_color))
        {
            SetLEDSoftBlink2(0, (uint16_t)(GROUP23_TOTAL - 1u), TEAM_RED_R, TEAM_RED_G, TEAM_RED_B, 3);
        }
        else
        {
            SetLEDSoftBlink2(0, (uint16_t)(GROUP23_TOTAL - 1u), TEAM_BLUE_R, TEAM_BLUE_G, TEAM_BLUE_B, 3);
        }
    }
}

/**
 * @brief  状态6：步骤4完成
 */
static void LED_State_Step4_Finish(uint8_t team_color)
{
    if (blink_state6_first)
    {
        blink_state6_first = 0;
        SetLEDSoftBlink1(0, (uint16_t)(GROUP1_TOTAL - 1u), COLOR_WHITE_R, COLOR_WHITE_G, COLOR_WHITE_B, 1);
        set_group23_team_solid(team_color);
    }
}

/**
 * @brief  状态7：步骤5进行中
 */
static void LED_State_Step5_Running(uint8_t team_color, uint8_t s2_value)
{
    uint8_t angle_column;
    uint8_t random_column_matched;
    uint8_t i;

    if (first_enter)
    {
        random_column = LED_Control_RandomColumn();
//        if (code1.set_mid != NULL)
//        {
//            code1.set_mid(&code1);
//        }
        first_enter = 0;
    }

    angle_column = LED_Control_AngleToColumn();
    random_column_matched = ((angle_column != 255u) && (angle_column == random_column)) ? 1u : 0u;

    if (s2_value == 2u)
    {
        if (random_column_matched)
        {
            is_step5_finish = 1;
            return;
        }

        step5_fail_request = 1;
        return;
    }
    for (i = 0u; i < GROUP1_COLUMNS; i++)
    {
        uint16_t led_start = (uint16_t)(i * GROUP1_LEDS_PER_COLUMN);
        uint16_t led_end = (uint16_t)(led_start + GROUP1_LEDS_PER_COLUMN - 1u);
        uint16_t j;

        if (led_end >= GROUP1_TOTAL)
        {
            led_end = (uint16_t)(GROUP1_TOTAL - 1u);
        }

        for (j = led_start; j <= led_end; j++)
        {
            if (i == random_column)
            {
                if (random_column_matched)
                {
                    WS2812_Set_Color(buffer1, j, GROUP1_TOTAL, COLOR_GREEN_R, COLOR_GREEN_G, COLOR_GREEN_B);
                }
                else if (clamp_team_color(team_color))
                {
                    WS2812_Set_Color(buffer1, j, GROUP1_TOTAL, TEAM_RED_R, TEAM_RED_G, TEAM_RED_B);
                }
                else
                {
                    WS2812_Set_Color(buffer1, j, GROUP1_TOTAL, TEAM_BLUE_R, TEAM_BLUE_G, TEAM_BLUE_B);
                }
            }
            else if (i == angle_column)
            {
                WS2812_Set_Color(buffer1, j, GROUP1_TOTAL, COLOR_WHITE_R, COLOR_WHITE_G, COLOR_WHITE_B);
            }
            else
            {
                WS2812_Set_Color(buffer1, j, GROUP1_TOTAL, COLOR_BLACK_R, COLOR_BLACK_G, COLOR_BLACK_B);
            }
        }
    }

    ws2812_refresh1();
    set_group23_team_solid(team_color);
}

/**
 * @brief  状态8：步骤5完成
 */
static void LED_State_Step5_Finish(uint8_t team_color)
{
    uint8_t i;

    for (i = 0u; i < GROUP1_COLUMNS; i++)
    {
        uint16_t led_start = (uint16_t)(i * GROUP1_LEDS_PER_COLUMN);
        uint16_t led_end = (uint16_t)(led_start + GROUP1_LEDS_PER_COLUMN - 1u);
        uint16_t j;

        if (led_end >= GROUP1_TOTAL)
        {
            led_end = (uint16_t)(GROUP1_TOTAL - 1u);
        }

        for (j = led_start; j <= led_end; j++)
        {
            if (i == random_column)
            {
                WS2812_Set_Color(buffer1, j, GROUP1_TOTAL, COLOR_GREEN_R, COLOR_GREEN_G, COLOR_GREEN_B);
            }
            else
            {
                WS2812_Set_Color(buffer1, j, GROUP1_TOTAL, COLOR_BLACK_R, COLOR_BLACK_G, COLOR_BLACK_B);
            }
        }
    }

    ws2812_refresh1();
    set_group23_team_solid(team_color);
}

/**
 * @brief  状态9：确认装配，回收提示
 */
static void LED_State_AssembleConfirmed_Recycling(uint8_t team_color)
{
    if (blink_state9_first)
    {
        blink_state9_first = 0;
        SetLEDSoftBlink1(0, (uint16_t)(GROUP1_TOTAL - 1u), COLOR_WHITE_R, COLOR_WHITE_G, COLOR_WHITE_B, 3);

        if (clamp_team_color(team_color))
        {
            SetLEDSoftBlink2(0, (uint16_t)(GROUP23_TOTAL - 1u), TEAM_RED_R, TEAM_RED_G, TEAM_RED_B, 3);
        }
        else
        {
            SetLEDSoftBlink2(0, (uint16_t)(GROUP23_TOTAL - 1u), TEAM_BLUE_R, TEAM_BLUE_G, TEAM_BLUE_B, 3);
        }
    }
}

/**
 * @brief  切换LED效果状态
 */
void LED_Control_SwitchState(LED_State_TypeDef *pstate, uint8_t team_color, uint8_t s2_value)
{
    LED_State_TypeDef state;

    if (pstate == NULL)
    {
        return;
    }

    if (!led_ctrl_inited)
    {
        LED_Control_Init();
    }

    state = *pstate;

    if (state != last_led_state)
    {
        LED_Control_ClearAllState();
        last_led_state = state;
    }

    if (state == LED_STATE_STEP2_FINISH)
    {
        WS2812_Set_Step2_Finish(1);
    }
    else
    {
        WS2812_Set_Step2_Finish(0);
    }

    switch (state)
    {
        case LED_STATE_MATCH_RUNNING_NO_ASSEMBLY:
            LED_State_MatchRunning_NoAssembly(team_color);
            break;

        case LED_STATE_MATCH_RUNNING_SELECTED_NOT_MOVED:
            LED_State_MatchRunning_SelectedNotMoved(team_color);
            break;

        case LED_STATE_MATCH_RUNNING_SELECTED_MOVED:
            LED_State_MatchRunning_SelectedMoved(team_color);
            break;

        case LED_STATE_STEP2_FINISH:
            LED_State_Step2_Finish(team_color);
            break;

        case LED_STATE_STEP3_FINISH:
            LED_State_Step3_Finish(team_color);
            break;

        case LED_STATE_STEP4_FINISH:
            LED_State_Step4_Finish(team_color);
            break;

        case LED_STATE_STEP5_RUNNING:
            LED_State_Step5_Running(team_color, s2_value);
            if (is_step5_finish)
            {
                state = LED_STATE_STEP5_FINISH;
                LED_State_Step5_Finish(team_color);
                last_led_state = LED_STATE_STEP5_FINISH;
            }
            break;

        case LED_STATE_STEP5_FINISH:
            LED_State_Step5_Finish(team_color);
            break;

        case LED_STATE_ASSEMBLE_CONFIRMED_RECYCLING:
            LED_State_AssembleConfirmed_Recycling(team_color);
            break;

        default:
            break;
    }

    *pstate = state;
}
