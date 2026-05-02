/**
  ******************************************************************************
  * @file    drv_can.c
  * @brief   CAN底层驱动
  ******************************************************************************
  * @attention
  * 
  * Copyright 2024 RobotPilots
  ******************************************************************************
  */
/* Includes ------------------------------------------------------------------*/
#include "drv_can.h"

/* Exported variables --------------------------------------------------------*/

/* Private function prototypes -----------------------------------------------*/
void CAN1_rxDataHandler(uint32_t canId, uint8_t *rxBuf);
void CAN2_rxDataHandler(uint32_t canId, uint8_t *rxBuf);

/* Private variables ---------------------------------------------------------*/
/**
  * @brief CAN1\CAN2实例
  */
extern CAN_HandleTypeDef hcan1;
extern CAN_HandleTypeDef hcan2;

CAN_RxFrameTypeDef hcan1RxFrame;
CAN_RxFrameTypeDef hcan2RxFrame;

/* Exported functions --------------------------------------------------------*/
/**
  * @brief  can接受中断，在stm32f4xx_hal_can.c内弱定义
  * @param  
  * @retval 
  */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
  
  if(hcan == &hcan1)
  {
		HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &hcan1RxFrame.header, hcan1RxFrame.data);
		
		CAN1_rxDataHandler(hcan1RxFrame.header.StdId, hcan1RxFrame.data);
  }
  else if(hcan == &hcan2)
  {
		HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &hcan2RxFrame.header, hcan2RxFrame.data);
		
		CAN2_rxDataHandler(hcan2RxFrame.header.StdId, hcan2RxFrame.data);
  }
  else 
  {
    return;
  }
}

/**
  * @brief  CAN发送数据
  * @param  hcan: CAN_HandleTypeDef
  * @param  stdId: 标准ID
  * @param  dat: 数组指针
  * @retval HAL_StatusTypeDef
  */
HAL_StatusTypeDef CAN_SendData(CAN_HandleTypeDef *hcan, uint32_t stdId, uint8_t *dat)
{
	CAN_TxHeaderTypeDef pHeader;
	uint32_t txMailBox;
	
	if((hcan->Instance != CAN1)&&(hcan->Instance != CAN2))
	{
		return HAL_ERROR;
	}
	
	pHeader.StdId = stdId;
	pHeader.IDE = CAN_ID_STD;
	pHeader.RTR = CAN_RTR_DATA;
	pHeader.DLC = 8;
	
	if(HAL_CAN_AddTxMessage(hcan, &pHeader, dat, (uint32_t*)CAN_TX_MAILBOX0) != HAL_OK)
	{
		if(HAL_CAN_AddTxMessage(hcan, &pHeader, dat, (uint32_t*)CAN_TX_MAILBOX1) != HAL_OK)
		{
			if(HAL_CAN_AddTxMessage(hcan, &pHeader, dat, (uint32_t*)CAN_TX_MAILBOX2) != HAL_OK)
			{
				return HAL_ERROR;
			}
		}
	}
	
	return HAL_OK;
}
/* rxData Handler [Weak] functions -------------------------------------------*/
/**
 *  @brief  [__WEAK] 需要在Protocol Layer中实现具体的 CAN1 处理协议
 */
__WEAK void CAN1_rxDataHandler(uint32_t rxId, uint8_t *rxBuf)
{
}

/**
 *  @brief  [__WEAK] 需要在Protocol Layer中实现具体的 CAN2 处理协议
 */
__WEAK void CAN2_rxDataHandler(uint32_t rxId, uint8_t *rxBuf)
{
}

/**
  * @brief  CAN滤波器初始化
  * @param  
  * @retval 
  */
void CAN_Filter_Init(void)
{
	HAL_CAN_Init(&hcan1);
	HAL_CAN_Init(&hcan2);
	
	CAN_FilterTypeDef can_filter_st;
	can_filter_st.FilterFIFOAssignment = CAN_RX_FIFO0;	//使用FIFO0
	can_filter_st.FilterActivation = ENABLE;			//使能滤波器
	can_filter_st.FilterMode = CAN_FILTERMODE_IDMASK;	//设置滤波器模式
	can_filter_st.FilterScale = CAN_FILTERSCALE_32BIT;	//设置比特数
    can_filter_st.FilterIdHigh = 0x0000;				//高位ID
	can_filter_st.FilterIdLow = 0x0000;					//低位ID
	can_filter_st.FilterMaskIdHigh = 0x0000;			//高位掩码
	can_filter_st.FilterMaskIdLow = 0x0000;				//低位掩码 注：此配置下没有过滤功能
	
	can_filter_st.FilterBank = 0;						//CAN1 过滤器组设置
	can_filter_st.SlaveStartFilterBank = 14;			//CAN2 起始过滤器组设置，CAN2是CAN1的Slaver
	HAL_CAN_ConfigFilter(&hcan1,&can_filter_st);		//应用配置到CAN1
	HAL_CAN_Start(&hcan1);								//启动CAN1
	/*使能CAN1中断*/
	HAL_CAN_ActivateNotification(&hcan1, CAN_IT_RX_FIFO0_MSG_PENDING);
	
	can_filter_st.FilterBank = 14;						//CAN2 过滤器组设置
	HAL_CAN_ConfigFilter(&hcan2,&can_filter_st);		//应用配置到CAN2
	HAL_CAN_Start(&hcan2);								//启动CAN2
	/*使能CAN2中断*/
	HAL_CAN_ActivateNotification(&hcan2, CAN_IT_RX_FIFO0_MSG_PENDING);
}
