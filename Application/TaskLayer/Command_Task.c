#include "Command_Task.h"
#include "led_control.h"
#include "ws2812.h"
#include "cmsis_os.h"
#include "FreeRTOS.h"
#include "task.h"
#include "rc_sensor.h"
#include "main.h"

//==================== 全局状态（便于在调试器中观察） ====================
LED_State_TypeDef state = LED_STATE_MATCH_RUNNING_NO_ASSEMBLY;

//==================== 外部遥控器对象（定义于 rc_sensor.c） ====================
extern rc_sensor_t rc_sensor;

//==================== 外部事件标志（由外部接口置 1） ====================
static volatile uint8_t flag_enter_assembly      = 0;
static volatile uint8_t flag_arm_in_place        = 0;
static volatile uint8_t flag_step2_finish        = 0;
static volatile uint8_t flag_step3_finish        = 0;
static volatile uint8_t flag_step4_finish        = 0;
static volatile uint8_t flag_start_step5         = 0;
static volatile uint8_t flag_assemble_confirmed  = 0;
static volatile uint8_t flag_reset_all           = 0;

//==================== 内部复位事件标志（用于同步清理 last_state/计时器） ====================
static volatile uint8_t flag_just_reset          = 0;

//==================== Step5 超时保护 ====================
#define STEP5_TIMEOUT_MS   (450000u)   // 45秒

//==================== LED 自检开关：1=仅运行灯带自检，0=正常状态机 ====================
#define LED_SELF_TEST_ENABLE  (0u)

//==================== Step4 -> Step5 延时 ====================
#define STEP4_TO_STEP5_DELAY_MS   (1000u)

//==================== 遥控器失联时强制全灭 ====================
static volatile uint8_t flag_force_led_off = 1;
static uint8_t step4_delay_started = 0;
static uint32_t step4_delay_tick = 0;

//==================== 外部接口函数 ====================
#define SET_FLAG(x,v) do { taskENTER_CRITICAL(); (x)=(v); taskEXIT_CRITICAL(); } while(0)

void CMD_SetEnterAssembly(uint8_t v)      { SET_FLAG(flag_enter_assembly, v); }
void CMD_SetArmInPlace(uint8_t v)         { SET_FLAG(flag_arm_in_place, v); }
void CMD_SetStep2Finish(uint8_t v)        { SET_FLAG(flag_step2_finish, v); }
void CMD_SetStep3Finish(uint8_t v)        { SET_FLAG(flag_step3_finish, v); }
void CMD_SetStep4Finish(uint8_t v)        { SET_FLAG(flag_step4_finish, v); }
void CMD_SetStartStep5(uint8_t v)         { SET_FLAG(flag_start_step5, v); }
void CMD_SetAssembleConfirmed(uint8_t v)  { SET_FLAG(flag_assemble_confirmed, v); }
void CMD_SetResetAll(uint8_t v)           { SET_FLAG(flag_reset_all, v); }

//==================== 内部取标志并清零（原子操作） ====================
static uint8_t fetch_and_clear(volatile uint8_t *pf)
{
    uint8_t v;
    taskENTER_CRITICAL();
    v = *pf;
    *pf = 0;
    taskEXIT_CRITICAL();
    return v;
}

//==================== RC 状态缓存 ====================
static uint8_t last_s1   = 0xFF;   // 用于检测 S1 档位变化
static uint8_t s1_cached = 1;      // 当前 S1 值
static uint8_t s2_cached = 1;      // 当前 S2 值
static uint8_t s2_confirm_latched = 0; // S2=2 的确认锁存，避免重复触发
static uint8_t step2_ch2_latched = 0;  // ch2 阈值锁存（避免 Step2 重复触发）

//==================== 内部清空所有事件标志，防止复位后旧标志误触发 ====================
static void Command_ClearAllEventFlags(void)
{
    taskENTER_CRITICAL();
    flag_enter_assembly     = 0;
    flag_arm_in_place       = 0;
    flag_step2_finish       = 0;
    flag_step3_finish       = 0;
    flag_step4_finish       = 0;
    flag_start_step5        = 0;
    flag_assemble_confirmed = 0;
    flag_reset_all          = 0;
    taskEXIT_CRITICAL();
}

//==================== 微动开关 GPIO 读取（只需修改这里） ====================
// 假设：微动按下接地，GPIO 上拉输入，按下时读取为 RESET（低电平）
// 若硬件相反（按下为高电平），只需修改 LIMIT_PRESSED_LEVEL 即可

#define LIMIT_PRESSED_LEVEL GPIO_PIN_RESET   // 按下=低
#define LIMIT_RELEASE_LEVEL GPIO_PIN_SET

// Step2/3/4 引脚在 main.h 中定义：LIM_STEP2/3/4_*

static inline uint8_t Limit2_RawPressed(void)
{
    return (HAL_GPIO_ReadPin(LIM_STEP2_GPIO_Port, LIM_STEP2_Pin) == LIMIT_PRESSED_LEVEL);
}
static inline uint8_t Limit3_RawPressed(void)
{
    return (HAL_GPIO_ReadPin(LIM_STEP3_GPIO_Port, LIM_STEP3_Pin) == LIMIT_PRESSED_LEVEL);
}
static inline uint8_t Limit4_RawPressed(void)
{
    return (HAL_GPIO_ReadPin(LIM_STEP4_GPIO_Port, LIM_STEP4_Pin) == LIMIT_PRESSED_LEVEL);
}

//==================== 微动开关去抖（轮询方式） ====================
#define LIMIT_DEBOUNCE_MS   (20u)   // 20ms 机械去抖
#define LIM2_FAIL_MS        (2000000u)  // lim2 连续失效判定阈值

typedef struct
{
    uint8_t  raw_last;
    uint8_t  stable;
    uint32_t last_change_tick;
} debounce_t;

static uint8_t Debounce_Update(debounce_t *d, uint8_t raw_now, uint32_t now_tick)
{
    if (raw_now != d->raw_last)
    {
        d->raw_last = raw_now;
        d->last_change_tick = now_tick;
    }

    if ((uint32_t)(now_tick - d->last_change_tick) >= LIMIT_DEBOUNCE_MS)
    {
        d->stable = raw_now;
    }
    return d->stable;
}

static debounce_t db_lim2 = {0};
static debounce_t db_lim3 = {0};
static debounce_t db_lim4 = {0};

// 锁存标志：防止某个开关按住时每轮都重复触发
static uint8_t latched_lim2 = 0;
static uint8_t latched_lim3 = 0;
static uint8_t latched_lim4 = 0;
static uint8_t lim2_fail_timing = 0;
static uint32_t lim2_fail_start_tick = 0;

//==================== 内部统一复位到初始状态 ====================
static void Command_ResetToInit(void)
{
    Command_ClearAllEventFlags();

    // 强制刷新 LED 控制内部状态，确保与状态机同步
    LED_Control_ForceResetAll();
    state = LED_STATE_MATCH_RUNNING_NO_ASSEMBLY;

    // 复位微动去抖与锁存状态，确保复位后判定有效
    uint32_t now = osKernelGetTickCount();
    db_lim2.raw_last = 0; db_lim2.stable = 0; db_lim2.last_change_tick = now;
    db_lim3.raw_last = 0; db_lim3.stable = 0; db_lim3.last_change_tick = now;
    db_lim4.raw_last = 0; db_lim4.stable = 0; db_lim4.last_change_tick = now;
    latched_lim2 = 0;
    latched_lim3 = 0;
    latched_lim4 = 0;
    lim2_fail_timing = 0;
    lim2_fail_start_tick = 0;

    // 遥控器相关缓存也回到默认，避免复位后被旧值卡住
    s1_cached = 1;
    s2_cached = 1;
    last_s1   = 0xFF;   // 让复位后第一次 S1=2/3 也能被识别为“变化”
    s2_confirm_latched = 0;
    step2_ch2_latched = 0;

    step4_delay_started = 0;
    step4_delay_tick = 0;

    SET_FLAG(flag_just_reset, 1);
}



//==================== 遥控器 S1 推进/复位逻辑 + 状态门控 ====================
// 约定：s1 == 3 -> 进入装配（推进到 SelectedNotMoved）
//      s1 == 2 -> 机械臂到位（推进到 SelectedMoved）
//      s1 == 1 -> 强制回到初始状态
static void Command_UpdateFlagsFromRC(void)
{
    uint8_t s1_now, s2_now;
    //int16_t ch2_now;

    taskENTER_CRITICAL();
    s1_now = rc_sensor.info->s1;
	s2_now = rc_sensor.info->s2;
    //ch2_now = rc_sensor.info->ch2;
    taskEXIT_CRITICAL();

    s1_cached = s1_now;
	s2_cached = s2_now;
	
    if (s2_now != 2)
    {
        s2_confirm_latched = 0; // 松开后解除锁存
    }
    else
    {
        if (!s2_confirm_latched && (state == LED_STATE_STEP5_FINISH))
        {
            s2_confirm_latched = 1;
            CMD_SetAssembleConfirmed(1);
        }
		
    }
    if (s1_now == 1)
    {
        if (state != LED_STATE_MATCH_RUNNING_NO_ASSEMBLY)
        {
            CMD_SetResetAll(1);
        }
        last_s1 = s1_now;
        return;
    }

    // Step2 条件：在 SelectedMoved 状态下，ch2>=330 触发一次
    // 通过阈值锁存避免重复触发
//    if (ch2_now < 330)
//    {
//        step2_ch2_latched = 0;
//    }
//    else
//    {
//        if (!step2_ch2_latched && (state == LED_STATE_MATCH_RUNNING_SELECTED_MOVED))
//        {
//            step2_ch2_latched = 1;
//            CMD_SetStep2Finish(1);
//        }
//    }

    if (s1_now != last_s1)
    {
        if (s1_now == 3)
        {
            if (state == LED_STATE_MATCH_RUNNING_NO_ASSEMBLY)
            {
                CMD_SetEnterAssembly(1);
            }
        }
        else if (s1_now == 2)
        {
            if (state == LED_STATE_MATCH_RUNNING_SELECTED_NOT_MOVED)
            {
                CMD_SetArmInPlace(1);
            }
        }
        last_s1 = s1_now;
    }
}

//==================== 微动开关驱动 Step2/3/4（去抖 + 状态门控 + 锁存） ====================
// 触发关系：
// - 微动2触发或 ch2 达阈值 => Step2 完成
// - 微动3触发 => Step3 完成
// - 微动4触发 => Step4 完成
// 关键点：
// 1) 仅在对应阶段处理对应开关，防止越级触发
// 2) 开关按住时通过锁存避免重复触发
static void Command_UpdateFlagsFromLimitSwitches(void)
{
    uint32_t now = osKernelGetTickCount();

    uint8_t lim2 = Debounce_Update(&db_lim2, Limit2_RawPressed(), now);
    uint8_t lim3 = Debounce_Update(&db_lim3, Limit3_RawPressed(), now);
    uint8_t lim4 = Debounce_Update(&db_lim4, Limit4_RawPressed(), now);

    // 松开后解除锁存，允许下次再次触发
    if (!lim2) latched_lim2 = 0;
    if (!lim3) latched_lim3 = 0;
    if (!lim4) latched_lim4 = 0;

    // ---- Step2 完成：ch2>=330 或 lim2=1，满足其一即可 ----
    if (state == LED_STATE_MATCH_RUNNING_SELECTED_MOVED)
    {
        if (lim2 && !latched_lim2)
        {
            latched_lim2 = 1;
            CMD_SetStep2Finish(1);
        }
    }

    // ---- Step2 之后装配过程中：lim2 连续为 0 超过阈值才判失败 ----
    if ((state == LED_STATE_STEP2_FINISH) ||
        (state == LED_STATE_STEP3_FINISH) ||
        (state == LED_STATE_STEP4_FINISH) ||
        (state == LED_STATE_STEP5_RUNNING) ||
        (state == LED_STATE_STEP5_FINISH))
    {
        if (!lim2)
        {
            if (!lim2_fail_timing)
            {
                lim2_fail_timing = 1;
                lim2_fail_start_tick = now;
            }
            else if ((uint32_t)(now - lim2_fail_start_tick) >= LIM2_FAIL_MS)
            {
                CMD_SetResetAll(1);
            }
        }
        else
        {
            lim2_fail_timing = 0;
            lim2_fail_start_tick = 0;
        }
    }
    else
    {
        lim2_fail_timing = 0;
        lim2_fail_start_tick = 0;
    }

    // ---- Step3 完成：在 Step2Finish 阶段等待 lim3 到位 ----
    if (state == LED_STATE_STEP2_FINISH)
    {
        if (lim3 && !latched_lim3)
        {
            latched_lim3 = 1;
            CMD_SetStep3Finish(1);
        }
    }

    // ---- Step4 完成：在 Step3Finish 阶段等待 lim4 到位 ----
    if (state == LED_STATE_STEP3_FINISH)
    {
        if (lim4 && !latched_lim4)
        {
            latched_lim4 = 1;
            CMD_SetStep4Finish(1);

        }
    }
}

//==================== 内部状态推进 ====================
static void Command_UpdateStateByFlags(void)
{
    // 遥控器离线：强制全灭
    if (rc_sensor.work_state == DEV_OFFLINE)
    {
        if (!flag_force_led_off)
        {
            Command_ResetToInit();
            flag_force_led_off = 1;
        }
        else
        {
            Command_ClearAllEventFlags();
        }
        return;
    }

    // 从离线恢复在线：先完整复位，再进入正常流程
    if (flag_force_led_off)
    {
        flag_force_led_off = 0;
        Command_ResetToInit();
        return;
    }

    // S1=1：保持初始态，避免每轮重复复位
    if (s1_cached == 1)
    {
        if (state != LED_STATE_MATCH_RUNNING_NO_ASSEMBLY)
        {
            Command_ResetToInit();
        }
        else
        {
            Command_ClearAllEventFlags();
        }
        return;
    }

    // 正常状态推进
    if (fetch_and_clear(&flag_reset_all))
    {
        Command_ResetToInit();
        return;
    }

    switch (state)
    {
        case LED_STATE_MATCH_RUNNING_NO_ASSEMBLY:
            if (fetch_and_clear(&flag_enter_assembly))
            {
                state = LED_STATE_MATCH_RUNNING_SELECTED_NOT_MOVED;
            }
            break;

        case LED_STATE_MATCH_RUNNING_SELECTED_NOT_MOVED:
            if (fetch_and_clear(&flag_arm_in_place))
            {
                state = LED_STATE_MATCH_RUNNING_SELECTED_MOVED;
            }
            break;

        case LED_STATE_MATCH_RUNNING_SELECTED_MOVED:
            if (fetch_and_clear(&flag_step2_finish))
            {
                state = LED_STATE_STEP2_FINISH;
            }
            break;

        case LED_STATE_STEP2_FINISH:
            if (fetch_and_clear(&flag_step3_finish))
            {
                state = LED_STATE_STEP3_FINISH;
            }
            break;

        case LED_STATE_STEP3_FINISH:
            if (fetch_and_clear(&flag_step4_finish))
            {
                state = LED_STATE_STEP4_FINISH;
                step4_delay_started = 1;
                step4_delay_tick = osKernelGetTickCount();
            }
            break;

        case LED_STATE_STEP4_FINISH:
            // Step4 完成后延时，再进入 Step5 运行态
            if (step4_delay_started &&
                ((uint32_t)(osKernelGetTickCount() - step4_delay_tick) >= STEP4_TO_STEP5_DELAY_MS))
            {
                state = LED_STATE_STEP5_RUNNING;
                step4_delay_started = 0;
            }
            break;

        case LED_STATE_STEP5_FINISH:
            if (fetch_and_clear(&flag_assemble_confirmed))
            {
                state = LED_STATE_ASSEMBLE_CONFIRMED_RECYCLING;
            }
            break;

        default:
            break;
    }
}

void StartCommandTask(void const * argument)
{
    static LED_State_TypeDef last_state = (LED_State_TypeDef)0xFF;

    static uint32_t step5_start_tick = 0;
    static uint8_t  step5_timing = 0;

    uint8_t team_color = 0;

#if LED_SELF_TEST_ENABLE
    ws2812_init();
    // 第一组灯效，范围 0 ~ GROUP1_TOTAL-1，默认 0~9
    // 参数依次为：编号、颜色、闪烁模式
    SetLEDSoftBlink1(0, 9, 254, 254, 0, 1);
    //SetLEDSoftBlink1(1, 1, 0, 254, 254, 0);
    // 第二/三组也点亮一颗，确认 TIM8 通道链路
    SetLEDSoftBlink2(0, 0, 255, 0, 0, 0);
#endif
	
    for(;;)
    {
#if LED_SELF_TEST_ENABLE
        WS2812_SoftBlink_Process();
        osDelay(10);
        continue;
#endif

        // 0) 遥控器输入：更新推进/复位信号
        Command_UpdateFlagsFromRC();
        if(state != LED_STATE_ASSEMBLE_CONFIRMED_RECYCLING && state != LED_STATE_STEP5_FINISH && state != LED_STATE_STEP5_RUNNING){
            if (s2_cached == 1)
            {
                team_color = 1;
            }
            else if (s2_cached == 3)
            {
                team_color = 0;
            }            
        }
		
        // 0.5) 若刚复位，重置状态缓存和计时
        if (fetch_and_clear(&flag_just_reset))
        {
            last_state       = (LED_State_TypeDef)0xFF;
            step5_timing     = 0;
            step5_start_tick = 0;
        }
		
        // 1) 微动输入：更新 Step2/3/4 事件
        Command_UpdateFlagsFromLimitSwitches();

        // 2) 根据事件推进状态（含离线保护）
        Command_UpdateStateByFlags();

        if (flag_force_led_off)
        {
            LED_Control_ForceResetAll();
            WS2812_SoftBlink_Process();
            osDelay(10);
            continue;
        }



        // 3) 状态变化检测（只在切到 Step5 时启动计时）
        if (state != last_state)
        {
            if (state == LED_STATE_STEP5_RUNNING)
            {
                step5_timing = 1;
                step5_start_tick = osKernelGetTickCount();
            }
            else
            {
                step5_timing = 0;
            }
            last_state = state;
        }

        // 4) 输出灯效（LED 模块内部可能将 Step5 RUNNING 改为 FINISH）
        LED_Control_SwitchState(&state, team_color, s2_cached);

        if (LED_Control_PopStep5Failure())
        {
            Command_ResetToInit();
            WS2812_SoftBlink_Process();
            osDelay(20);
            continue;
        }

        // 5) Step5 超时保护：超时则统一复位
        if (state == LED_STATE_STEP5_RUNNING && step5_timing)
        {
            if ((uint32_t)(osKernelGetTickCount() - step5_start_tick) > STEP5_TIMEOUT_MS)
            {
                step5_timing = 0;
                CMD_SetResetAll(1);
            }
        }

        WS2812_SoftBlink_Process();
        osDelay(20);
    }
}
