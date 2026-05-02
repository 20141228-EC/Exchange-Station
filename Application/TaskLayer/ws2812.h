#ifndef __WS2812_H
#define __WS2812_H

#include "main.h"
#include "cmsis_os.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef GROUP1_TOTAL
#define GROUP1_TOTAL             (72u)
#endif

#ifndef GROUP2_TOTAL
#define GROUP2_TOTAL             (14u)
#endif

#ifndef GROUP3_TOTAL
#define GROUP3_TOTAL             (23u)
#endif

#ifndef GROUP23_TOTAL
#define GROUP23_TOTAL            (GROUP2_TOTAL + GROUP3_TOTAL)
#endif

#ifndef GROUP1_COLUMNS
#define GROUP1_COLUMNS           (36u)
#endif

#ifndef GROUP1_LEDS_PER_COLUMN
#define GROUP1_LEDS_PER_COLUMN   ((GROUP1_TOTAL) / (GROUP1_COLUMNS))
#endif

#define LED_NUM1                 (GROUP1_TOTAL)
#define LED_NUM2                 (GROUP23_TOTAL)

#define WS2812_BITS_PER_LED      (24u)
#define WS2812_RESET_SLOTS       (224u)

#define GROUP1_BUF_SIZE          (LED_NUM1 * WS2812_BITS_PER_LED + WS2812_RESET_SLOTS)
#define GROUP23_BUF_SIZE         (LED_NUM2 * WS2812_BITS_PER_LED + WS2812_RESET_SLOTS)

#define WS0                      (70u)
#define WS1                      (140u)

#define BLINK_DISABLE            (0u)
#define BLINK_ENABLE             (1u)

extern uint16_t buffer1[GROUP1_BUF_SIZE];
extern uint16_t buffer2[GROUP23_BUF_SIZE];

/* 调试计数（Keil Watch可直接观察） */
extern volatile uint32_t ws2812_dbg_start1;
extern volatile uint32_t ws2812_dbg_start2;
extern volatile uint32_t ws2812_dbg_done1;
extern volatile uint32_t ws2812_dbg_done2;
extern volatile uint32_t ws2812_dbg_err1;
extern volatile uint32_t ws2812_dbg_err2;
extern volatile uint32_t ws2812_dbg_last_status1;
extern volatile uint32_t ws2812_dbg_last_status2;

void ws2812_init(void);
void ws2812_refresh1(void);
void ws2812_refresh2(void);

/* 输入顺序为 RGB，底层按 GRB 编码 */
void WS2812_Set_Color(uint16_t *buffer, uint16_t index, uint16_t total_led,
                      uint8_t r, uint8_t g, uint8_t b);

void TurnOff1(uint16_t start, uint16_t end);
void TurnOff2(uint16_t start, uint16_t end);

void SetLEDSoftBlink1(uint16_t start, uint16_t end,
                      uint8_t r, uint8_t g, uint8_t b, uint8_t hz);
void SetLEDSoftBlink2(uint16_t start, uint16_t end,
                      uint8_t r, uint8_t g, uint8_t b, uint8_t hz);

void WS2812_Set_Group23_Soft_Blink(uint8_t group_id,
                                   uint8_t r, uint8_t g, uint8_t b,
                                   uint8_t hz, uint8_t blink_enable);
void WS2812_Set_Step2_Finish(uint8_t enable);
void WS2812_Clear_Blink_State(void);
void WS2812_SoftBlink_Process(void);

#ifdef __cplusplus
}
#endif

#endif
