#ifndef __COMMAND_TASK
#define __COMMAND_TASK

#include "main.h"
#include "cmsis_os.h"
#include "led_control.h"

extern LED_State_TypeDef state;

void StartCommandTask(void const * argument);

void CMD_SetEnterAssembly(uint8_t v);
void CMD_SetArmInPlace(uint8_t v);
void CMD_SetStep2Finish(uint8_t v);
void CMD_SetStep3Finish(uint8_t v);
void CMD_SetStep4Finish(uint8_t v);
void CMD_SetStartStep5(uint8_t v);
void CMD_SetAssembleConfirmed(uint8_t v);
void CMD_SetResetAll(uint8_t v);

#endif
