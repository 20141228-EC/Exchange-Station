#include "led_protocol.h"
#include "rp_math.h"

static void Red_LED_Set(void);
static void Red_LED_Reset(void);
static void Blue_LED_Set(void);
static void Blue_LED_Reset(void);
static void Green_LED_Set(void);
static void Green_LED_Reset(void);
static void LED_Color_Set(Led_t* My_LED);
/**
 *	@brief	   初始化LED变量
 *  @param     Led_t *My_LED     LED结构体变量
 *  @retval    none
 */
void LED_Init(Led_t* My_LED)
{
	Led_Color_info_t* My_color = My_LED->info->color;
	
	//对颜色成分越界行为进行限制
	My_color->blue_account = constrain(My_color->blue_account, 0, 10);
	My_color->red_account = constrain(My_color->red_account, 0, 10);
	My_color->green_account = constrain(My_color->green_account, 0, 10);
	
	My_LED->color_set = LED_Color_Set;
}

/**
 *	@brief	   以100Hz的软件PWM波实现点亮特定颜色的LED
 *  @param     Led_t *My_LED     LED结构体变量
 *  @retval    none
 */
static void LED_Color_Set(Led_t* My_LED)
{
	static uint8_t i = 0;
	
	if(My_LED->info->color->blue_account > i)
	{
		Blue_LED_Set();
	}
	else
	{
		Blue_LED_Reset();
	}
	
	if(My_LED->info->color->green_account > i)
	{
		Green_LED_Set();
	}
	else
	{
		Green_LED_Reset();
	}
	
	if(My_LED->info->color->red_account > i)
	{
		Red_LED_Set();
	}
	else
	{
		Red_LED_Reset();
	}
	
	i ++;
	if(i > 10)
	{
		i = 0;
	}
	
}

/*---------------------工具函数-----------------------*/
/**
 *	@brief	点亮红灯
 */
static void Red_LED_Set(void)
{
	HAL_GPIO_WritePin(LED_R_GPIO_Port, LED_R_Pin, GPIO_PIN_SET);
}

/**
 *	@brief	熄灭红灯
 */
static void Red_LED_Reset(void)
{
	HAL_GPIO_WritePin(LED_R_GPIO_Port, LED_R_Pin, GPIO_PIN_RESET);
}

/**
 *	@brief	点亮蓝灯
 */
static void Blue_LED_Set(void)
{
	HAL_GPIO_WritePin(LED_B_GPIO_Port, LED_B_Pin, GPIO_PIN_SET);
}

/**
 *	@brief	熄灭蓝灯
 */
static void Blue_LED_Reset(void)
{
	HAL_GPIO_WritePin(LED_B_GPIO_Port, LED_B_Pin, GPIO_PIN_RESET);
}

/**
 *	@brief	点亮绿灯
 */
static void Green_LED_Set(void)
{
	HAL_GPIO_WritePin(LED_G_GPIO_Port, LED_G_Pin, GPIO_PIN_SET);
}

/**
 *	@brief	熄灭绿灯
 */
static void Green_LED_Reset(void)
{
	HAL_GPIO_WritePin(LED_G_GPIO_Port, LED_G_Pin, GPIO_PIN_RESET);
}
