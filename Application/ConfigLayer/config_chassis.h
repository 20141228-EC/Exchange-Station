#ifndef __CONFIG_CHASSIS_H
#define __CONFIG_CHASSIS_H

#define OFF_GROUND_TEST 0

#define TIME_STEP			0.002f//任务运行周期，单位：s

#define WHEEL_RADIUS  0.075f//驱动轮半径，单位：m

#define TAR_LEG_LENGTH_INITIAL   (0.18f)//初始目标腿长

#define OFF_GROUND_SUPPORT 20.f//离地支持力阈值，单位：N

//串联腿杆长
#define l1    0.215f//大腿
#define l2    0.258f//小腿

//各杆质心系数
#define l1_cen 0.4642f
#define l2_cen 0.56611f
#define l3_cen 0.5555f
#define l4_cen 0.4642f

//各杆质量
#define m_l1 0.056f
#define m_l2 0.056f
#define m_l3 0.042f
#define m_l4 0.037f

//单腿质量，四杆总和
#define m_l (m_l1 + m_l2 + m_l3 + m_l4)

//驱动轮质量（算上定子）
#define mw  0.450f

//机体质量
#define mb 7.5f  //kg
#define g  9.81f

//整车旋转半径
#define Rl 0.231f

//车体转向运动最大速度
#define MAX_SPIN_SPEED           3.0f    //单位：rad/s 可得最大线速度为0.89075m/s
//腿长改变最大速度
#define MAX_LIFT_SPEED           0.1f    //单位：m/s

#define MAX_LEG_LENGTH           0.345f
#define MIN_LEG_LENGTH           0.14f//0.145
/*到水平面的夹角0.72780229808*/
#define R_F_HORIZON_ANGLE (-1.35225961192f)
#define R_B_HORIZON_ANGLE (-2.15294017808f)
#define L_F_HORIZON_ANGLE (-0.98997332808f)
#define L_B_HORIZON_ANGLE (-1.42042682192f)

/*电机编码器值递增方向，上限位往下增为1， 上限位往下减为-1*/
#define R_F_TIME  -1.f	
#define R_B_TIME  1.f
#define L_F_TIME  1.f
#define L_B_TIME  -1.f

/*卸力阻尼时间与阻尼系数*/
#define DAMPING_DELAY_MAX_CNT     3000   //阻尼持续时间2.5s
#define Wheel_Damping_Coefficient 0.005f //
#define Sd_Damping_Coefficient    0.002f

/*软件限位相关，保护机械结构*/
#define LIMIT_RANGE      (20.f)

#define R_PHI1_UP_ANGLE    (219.f)
#define R_PHI4_UP_ANGLE    (-36.f)

#define L_PHI1_UP_ANGLE    (222.f)
#define L_PHI4_UP_ANGLE    (-38.f)

#define R_PHI1_GATE (R_PHI1_UP_ANGLE - LIMIT_RANGE)
#define R_PHI4_GATE (R_PHI4_UP_ANGLE + LIMIT_RANGE)
#define L_PHI1_GATE (L_PHI1_UP_ANGLE - LIMIT_RANGE)
#define L_PHI4_GATE (L_PHI4_UP_ANGLE + LIMIT_RANGE)

#define SD_POS_FIX_TOR_K			(30.f)   //关节限位力矩补偿系数 10度1N

#define DISTANCE_ERR_MAX      0.55f

#define MAX_STRAIGHT_SPEED	2.f
#define YAW_ERR_MAX           0.35f  //单位：rad 0.785

#endif
