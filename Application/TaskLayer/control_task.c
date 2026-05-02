/**
  ******************************************************************************
  * @file    control_task.c
  * @brief   ��������,����������̨�ͷ������
  ******************************************************************************
  */
#include "control_task.h"
#include "code_sensor.h"
float angle;
void StartCtrlTask(void const * argument)
{

	for(;;)
	{
		code1.receive_encoder(&code1);
		angle = code1.rx_info->angle_raw * 360.0f / 4096.0f;
		osDelay(1);
	  
	}
}
