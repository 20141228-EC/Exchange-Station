/**
  ******************************************************************************
  * @file    UI_task.c
  * @brief   UI更新任务
  ******************************************************************************
  */
#include "Ui_Task.h"
#include "led.h"
#include "code_sensor.h"
void StartUITask(void const * argument)
{
		for(;;)
	{
		LED1.color_set(&LED1);
		if(code1.state->status == DEV_OFFLINE)
		{
			LED1.info->color->green_account = 0;
			LED1.info->color->red_account = 10;
		}
		osDelay(1);
	}
}
	