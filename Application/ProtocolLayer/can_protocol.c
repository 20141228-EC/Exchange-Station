#include "can_protocol.h"
#include "code_sensor.h"
/**
 *  @brief  CAN1 接收数据
 */
void CAN1_rxDataHandler(uint32_t rxId, uint8_t *rxBuf)
{
	switch (rxId)
	{
		case 14:
		code1.rx(&code1, rxBuf);
		break;
		case 1:
		code1.rx(&code1, rxBuf);
		break;
		case 2:
		code1.rx(&code1, rxBuf);
		
		case 12:
		code1.rx(&code1, rxBuf);
		break;
		default:
			break;
	}
}

/**
 *  @brief  CAN2 接收数据
 */
void CAN2_rxDataHandler(uint32_t rxId, uint8_t *rxBuf)
{
	switch (rxId)
	{
		case 0x001:
		code1.rx(&code1, rxBuf);
		break;
		default:
			break;
	}
}
