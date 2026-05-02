/**
  ******************************************************************************
  * @file    drv_can.h
  * @brief   CAN driver header file
  ******************************************************************************
  * @attention
  * 
  * Copyright 2024 RobotPilots
  ******************************************************************************
  */
#ifndef __DRV_CAN_H
#define __DRV_CAN_H

/* Includes ------------------------------------------------------------------*/
#include "stm32f4xx_hal.h"
#include "rp_driver_config.h"

/* Exported variables --------------------------------------------------------*/

/** @defgroup CAN_Tx_Mailboxes CAN Tx Mailboxes
  * @{
  */
#define CAN_TX_MAILBOX0             (0x00000001U)  /*!< Tx Mailbox 0  */
#define CAN_TX_MAILBOX1             (0x00000002U)  /*!< Tx Mailbox 1  */
#define CAN_TX_MAILBOX2             (0x00000004U)  /*!< Tx Mailbox 2  */

/* Private typedef -----------------------------------------------------------*/
/**
  * @brief CAN1\CAN2
  */
typedef struct {
	CAN_RxHeaderTypeDef header;
	uint8_t				data[8];
} CAN_RxFrameTypeDef;

/* Exported functions --------------------------------------------------------*/
void CAN_Filter_Init(void);
HAL_StatusTypeDef CAN_SendData(CAN_HandleTypeDef *hcan, uint32_t stdId, uint8_t *dat);
extern CAN_HandleTypeDef hcan1;
extern CAN_HandleTypeDef hcan2;
#endif
