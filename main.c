/**********************************************************
                       康威电子
功能：stm32f103rct6控制AD9910模块输出三角波
接口：控制引脚接口请参照AD9910.H
 
**********************************************************/

//#include "stm32_config.h"
//#include "AD9910.h"
//#include "delay.h"
//#include "usart.h"
//#include "stdlib.h"


//int main(void)
//{
//	MY_NVIC_PriorityGroup_Config(NVIC_PriorityGroup_2);	//设置中断分组
//	delay_init(72);	//初始化延时函数
//	delay_ms(300);	//延时一会儿，等待上电稳定

// 
//	
//	
//	//代码移植建议
//	//1.修改头文件AD9910.H中，自己控制板实际需要使用哪些控制引脚。如UP_DAT脚改成PC3控制，则定义"#define UP_DAT PCout(3)" 
//	//2.修改C文件AD9910V1.C中，AD9110_IOInit函数，所有用到管脚的GPIO输出功能初始化
//	//3.完成
//	
//	
//	Init_AD9910();					//AD9910控制脚及寄存器初始化
//	AD9910_RAM_WAVE_Set(SQUARE_WAVE);	//设置模块输出三角波TRIG_WAVE：三角波，SQUARE_WAVE：方波，SINC_WAVE：SINC波)
//	
//	

//	while(1);
//		





#include "stm32_config.h"
#include "AD9910.h"
#include "usart.h"
#include "string.h"
#include "stdio.h"
#include "stdlib.h"
uint32_t ram_step = 1;   
uint32_t g_current_freq = 1000000;
uint16_t g_current_amp  = 16383;
uint8_t  g_wave_mode    = 0;
uint8_t  sweep_running = 0;  // 自动扫频标志


// DRCTL 引脚初始化
void DRCTL_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_8;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_Out_PP;  // 推挽输出
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStruct);


}

void Parse_UART_Command(void);

int main(void)
{
    MY_NVIC_PriorityGroup_Config(NVIC_PriorityGroup_2);
    delay_init(72);
    USARTx_Init(115200);
    DRCTL_GPIO_Init();  // 必须初始化
    delay_ms(300);

    Init_AD9910();
    AD9910_FreWrite(g_current_freq);
    AD9910_AmpWrite(g_current_amp);

    printf("===== AD9910 自动扫频版 =====\r\n");
    printf("W0=正弦  W1=三角  W2=方波  W3=SINC  W4=锯齿波  W5=脉冲波\r\n");
    printf("Fxxxx=频率  Axxxx=幅度 \r\n");
    printf("S1=启动自动扫频  S0=停止\r\n");

    while(1)
    {
        Parse_UART_Command();

        // ==================== 自动扫频主循环 ====================
        if(sweep_running)
        {
           DRCTL = 1;
		       delay_ms(500);
		       DRCTL = 0;
		       delay_ms(500);
        }
    }
}

void Parse_UART_Command(void)
{
    uint8_t len;
    char *cmd;

    if((USART_RX_STA & 0x3FFF) > 20)
    {
        USART_RX_STA = 0;
        memset(USART_RX_BUF, 0, sizeof(USART_RX_BUF));
    }

    if(USART_RX_STA & 0x8000)
    {
        len = USART_RX_STA & 0x3FFF;
        USART_RX_BUF[len] = 0;
        cmd = (char*)USART_RX_BUF;

        // 波形切换
        if(cmd[0] == 'W' || cmd[0] == 'w')
        {
            sweep_running = 0;  // 切波形先停止扫频

            g_wave_mode = cmd[1] - '0';
            if(g_wave_mode == 0)
            {
                Init_AD9910();
                AD9910_FreWrite(g_current_freq);
                AD9910_AmpWrite(g_current_amp);
                printf(" 正弦波\r\n");
            }
            else if(g_wave_mode == 1)
            {
                AD9910_RAM_WAVE_Set(TRIG_WAVE);
                printf(" 三角波\r\n");
            }
            else if(g_wave_mode == 2)
            {
                AD9910_RAM_WAVE_Set(SQUARE_WAVE);
                printf(" 方波\r\n");
            }
            else if(g_wave_mode == 3)
            {
                AD9910_RAM_WAVE_Set(SINC_WAVE);
                printf("SINC波\r\n");
            }
						else if(g_wave_mode == 4)  // 锯齿波
            {
                AD9910_RAM_WAVE_Set(SAWTOOTH_WAVE);
                printf(" 锯齿波\r\n");
            }
            else if(g_wave_mode == 5)  // 脉冲波
            {
                AD9910_RAM_WAVE_Set(PULSE_WAVE);
                printf(" 脉冲波\r\n");
            }
        }

        // 频率
        else if(cmd[0] == 'F' || cmd[0] == 'f')
        {
            g_current_freq = atol(cmd+1);
            if(g_wave_mode == 0 && !sweep_running)
            {
                AD9910_FreWrite(g_current_freq);
                printf("频率：%lu Hz\r\n", g_current_freq);
            }
            // 三角/方波/SINC 用新函数自动算步进
        else
           {
               AD9910_WAVE_ENUM wav = TRIG_WAVE;
               if(g_wave_mode == 1) wav = TRIG_WAVE;
               if(g_wave_mode == 2) wav = SQUARE_WAVE;
               if(g_wave_mode == 3) wav = SINC_WAVE;
               if(g_wave_mode == 4) wav = SAWTOOTH_WAVE;
               if(g_wave_mode == 5) wav = PULSE_WAVE;
               AD9910_RAM_SetFreq(g_current_freq, wav);
               printf("频率：%lu Hz \r\n", g_current_freq);
    }
        }

        // 幅度
        else if(cmd[0] == 'A' || cmd[0] == 'a')
        {
            g_current_amp = atoi(cmd+1);
            if(g_current_amp > 16383) g_current_amp = 16383;
            if(g_wave_mode == 0 && !sweep_running)
            {
                AD9910_AmpWrite(g_current_amp);
                printf(" 幅度：%d\r\n", g_current_amp);
            }
            else printf("正弦波下可改\r\n");
        }

        // 启动 / 停止自动扫频
        else if(cmd[0] == 'S' || cmd[0] == 's')
        {
            if(cmd[1] == '1')
            {
                // 进入正弦扫频模式
                g_wave_mode = 0;
                Init_AD9910();
                AD9910_DRG_FreInit_AutoSet(DISABLE);
                // 扫频范围：100kHz ~ 10MHz
                AD9910_DRG_FrePara_Set(100000, 100000000, 100, 100, 100,100);	

                sweep_running = 1;  // 启动自动循环
                printf("自动扫频已启动\r\n");
               
            }
            else if(cmd[1] == '0')
            {
                sweep_running = 0;  // 停止
                Init_AD9910();
                AD9910_FreWrite(g_current_freq);
                AD9910_AmpWrite(g_current_amp);
                printf("已停止扫频 → 正弦波\r\n");
            }
        }

        else printf(" 未知指令\r\n");

        USART_RX_STA = 0;
        memset(USART_RX_BUF, 0, len);
    }
}


