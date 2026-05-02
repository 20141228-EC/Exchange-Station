/**
 ******************************************************************************
 * @file    led_protocol.h
 * @brief   LED协议层
 ******************************************************************************
 * @attention
 *
 * Copyright 2024 RobotPilots
 ******************************************************************************
 */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __LED_PROTOCOL_H
#define __LED_PROTOCOL_H

/* Includes ------------------------------------------------------------------*/
#include "driver.h"
typedef struct Led_Color_info_struct{
	uint8_t blue_account;//蓝色占比0-10
	
	uint8_t red_account;//红色占比0-10
	
	uint8_t green_account;//绿色占比0-10
	
}Led_Color_info_t;

typedef struct Led_info_struct{
	Led_Color_info_t* color;
}Led_info_t;


typedef struct Led_struct{
	Led_info_t* info;
	
	void (*init)(struct Led_struct* My_LED);
	
	void (*color_set)(struct Led_struct* My_LED);
}Led_t;

void LED_Init(Led_t* My_LED);

#endif