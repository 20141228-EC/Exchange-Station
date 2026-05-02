#include "code_sensor.h"
#include "drv_can.h"
Code_BRT_Born_Info_t code1_born ={
	.stdId = 1,
	
	.hcan = &hcan1,
};

Code_BRT_Rx_Info_t code1_rx_info;

Code_BRT_Tx_Info_t code1_tx_info;

Code_BRT_State_t code1_state;

Code_BRT_t code1 = {
	.born_info = &code1_born,
	
	.rx_info = &code1_rx_info,
	
	.tx_info = &code1_tx_info,
	
	.state = &code1_state,
	
	.init = BRT_Code_Init,
	
};
