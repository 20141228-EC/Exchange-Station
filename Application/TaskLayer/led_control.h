#ifndef __LED_CONTROL_H
#define __LED_CONTROL_H

#include "main.h"
#include "ws2812.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    LED_STATE_MATCH_RUNNING_NO_ASSEMBLY = 0,
    LED_STATE_MATCH_RUNNING_SELECTED_NOT_MOVED,
    LED_STATE_MATCH_RUNNING_SELECTED_MOVED,
    LED_STATE_STEP2_FINISH,
    LED_STATE_STEP3_FINISH,
    LED_STATE_STEP4_FINISH,
    LED_STATE_STEP5_RUNNING,
    LED_STATE_STEP5_FINISH,
    LED_STATE_ASSEMBLE_CONFIRMED_RECYCLING,
} LED_State_TypeDef;

#define TEAM_RED_R      (255u)
#define TEAM_RED_G      (0u)
#define TEAM_RED_B      (0u)

#define TEAM_BLUE_R     (0u)
#define TEAM_BLUE_G     (0u)
#define TEAM_BLUE_B     (255u)

#define COLOR_WHITE_R   (255u)
#define COLOR_WHITE_G   (255u)
#define COLOR_WHITE_B   (255u)

#define COLOR_GREEN_R   (0u)
#define COLOR_GREEN_G   (255u)
#define COLOR_GREEN_B   (0u)

#define COLOR_BLACK_R   (0u)
#define COLOR_BLACK_G   (0u)
#define COLOR_BLACK_B   (0u)

void LED_Control_Init(void);
void LED_Control_ClearAllState(void);
void LED_Control_ForceResetAll(void);
uint8_t LED_Control_PopStep5Failure(void);
void LED_Control_SwitchState(LED_State_TypeDef *pstate, uint8_t team_color, uint8_t s2_value);

#ifdef __cplusplus
}
#endif

#endif
