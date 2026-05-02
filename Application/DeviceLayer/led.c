#include "led.h"

Led_Color_info_t LED1_color = 
{
	.blue_account = 0,
	
	.red_account = 0,
	
	.green_account = 10,
};

Led_info_t LED1_info = 
{
	.color = &LED1_color,
};

Led_t LED1 =
{
	.info = &LED1_info,
	
	.init = LED_Init,
};
