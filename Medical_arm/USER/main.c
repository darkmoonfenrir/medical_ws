#include "led.h"
#include "delay.h"
#include "key.h"
#include "sys.h"
#include "lcd.h"
#include "usart.h"
#include "GBK_LibDrive.h"
#include "timer.h"
#include "max30102.h"
#include "algorithm.h"
#include "iic.h"
#include "gy906.h"
#include "Text.h"
#include "Emm_V5.h"

void speaker(u8 people);

#define SWD_ENABLE       0X01
#define JTAG_SWD_ENABLE  0X00
#define JTAG_SWD_DISABLE 0X02
#define MAX_BRIGHTNESS 255
#define INTERRUPT_REG 0X00

uint32_t aun_ir_buffer[500];  // IR LED   红外光数据，用于计算血氧
int32_t n_ir_buffer_length;   // 数据长度
uint32_t aun_red_buffer[500]; // Red LED	红光数据，用于计算心率曲线以及计算心率
int32_t n_sp02;               // SPO2值
int8_t ch_spo2_valid;         // 用于显示SP02计算是否有效的指示符
int32_t n_heart_rate;         // 心率值
int8_t ch_hr_valid;           // 用于显示心率计算是否有效的指示符

uint8_t Temp;

uint32_t un_min, un_max, un_prev_data;
int i;
int32_t n_brightness;
float f_temp;
// u8 temp_num=0;
u8 temp[6];
u8 str[100];
u8 dis_hr = 0, dis_spo2 = 0;

u8 Play1[6]    = {0xAA, 0X07, 0x02, 0x00, 0x01, 0xb4};
u8 Play2[6]    = {0xAA, 0X07, 0x02, 0x00, 0x02, 0xb5};
int count      = 0;
bool init_flag = false;

void measure_init()
{
    int i = 0;
    SMBus_Init();
    MAX30102_Init();
    un_min             = 0x3FFFF;
    un_max             = 0;
    n_ir_buffer_length = 500; // 缓冲区长度为100，可存储以100sps运行的5秒样本
    // 读取前500个样本，并确定信号范围
    for (i = 0; i < n_ir_buffer_length; i++) {
        while (MAX30102_INT == 1); // 等待，直到中断引脚断言

        max30102_FIFO_ReadBytes(REG_FIFO_DATA, temp);
        aun_red_buffer[i] = (long)((long)((long)temp[0] & 0x03) << 16) | (long)temp[1] << 8 | (long)temp[2]; // 将值合并得到实际数字
        aun_ir_buffer[i]  = (long)((long)((long)temp[3] & 0x03) << 16) | (long)temp[4] << 8 | (long)temp[5]; // 将值合并得到实际数字

        if (un_min > aun_red_buffer[i])
            un_min = aun_red_buffer[i]; // 更新计算最小值
        if (un_max < aun_red_buffer[i])
            un_max = aun_red_buffer[i]; // 更新计算最大值
    }
    un_prev_data = aun_red_buffer[i];
    // 计算前500个样本（前5秒的样本）后的心率和血氧饱和度
    maxim_heart_rate_and_oxygen_saturation(aun_ir_buffer, n_ir_buffer_length, aun_red_buffer, &n_sp02, &ch_spo2_valid, &n_heart_rate, &ch_hr_valid);
}
void measure()
{
    
    // 舍去前100组样本，并将后400组样本移到顶部，将100~500缓存数据移位到0~400
    for (i = 100; i < 500; i++) {
        aun_red_buffer[i - 100] = aun_red_buffer[i]; // 将100-500缓存数据移位到0-400
        aun_ir_buffer[i - 100]  = aun_ir_buffer[i];  // 将100-500缓存数据移位到0-400

        // update the signal min and max
        if (un_min > aun_red_buffer[i]) // 寻找移位后0-400中的最小值
            un_min = aun_red_buffer[i];
        if (un_max < aun_red_buffer[i]) // 寻找移位后0-400中的最大值
            un_max = aun_red_buffer[i];
    }
    // 在计算心率前取100组样本，取的数据放在400-500缓存数组中
    for (i = 400; i < 500; i++) {
        un_prev_data = aun_red_buffer[i - 1]; // 在计算心率前取100组样本，取的数据放在400-500缓存数组中
        while (MAX30102_INT == 1);
        max30102_FIFO_ReadBytes(REG_FIFO_DATA, temp);                                                        // 读取传感器数据，赋值到temp中
        aun_red_buffer[i] = (long)((long)((long)temp[0] & 0x03) << 16) | (long)temp[1] << 8 | (long)temp[2]; // 将值合并得到实际数字，数组400-500为新读取数据
        aun_ir_buffer[i]  = (long)((long)((long)temp[3] & 0x03) << 16) | (long)temp[4] << 8 | (long)temp[5]; // 将值合并得到实际数字，数组400-500为新读取数据
        if (aun_red_buffer[i] > un_prev_data)                                                                // 用新获取的一个数值与上一个数值对比
        {
            f_temp = aun_red_buffer[i] - un_prev_data;
            f_temp /= (un_max - un_min);
            f_temp *= MAX_BRIGHTNESS; // 公式（心率曲线）=（新数值-旧数值）/（最大值-最小值）*255
            n_brightness -= (int)f_temp;
            if (n_brightness < 0)
                n_brightness = 0;
        } else {
            f_temp = un_prev_data - aun_red_buffer[i];
            f_temp /= (un_max - un_min);
            f_temp *= MAX_BRIGHTNESS; // 公式（心率曲线）=（旧数值-新数值）/（最大值-最小值）*255
            n_brightness += (int)f_temp;
            if (n_brightness > MAX_BRIGHTNESS)
                n_brightness = MAX_BRIGHTNESS;
        }
        // 通过UART将样本和计算结果发送到终端程序
        if (ch_hr_valid == 1 && n_heart_rate < 120) //**/ ch_hr_valid == 1 && ch_spo2_valid ==1 && n_heart_rate<120 && n_sp02<101
        {
            dis_hr   = n_heart_rate;
            dis_spo2 = n_sp02;
        } else {
            dis_hr   = 0;
            dis_spo2 = 0;
        }
    }
    maxim_heart_rate_and_oxygen_saturation(aun_ir_buffer, n_ir_buffer_length, aun_red_buffer, &n_sp02, &ch_spo2_valid, &n_heart_rate, &ch_hr_valid);
    u8 heart_rate[20];
    sprintf((char *)heart_rate, "HR: %d     ", dis_hr);
    Draw_Font24B(24, 20, RED, heart_rate);
    float temp = SMBus_ReadTemp();
    u8 lcd_display[20];
    sprintf((char *)lcd_display, "temperature: %.2f ", temp);
    Draw_Font24B(24, 50, RED, lcd_display);
    delay_ms(1000);
}
int main(void)
{

    delay_init();                                   // 延时函数初始化
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2); // 设置NVIC中断分组2:2位抢占优先级，2位响应优先级
    JTAG_Set(JTAG_SWD_DISABLE);                     //=====关闭JTAG接口
    JTAG_Set(SWD_ENABLE);                           //=====打开SWD接口 可以利用主板的SWD接口调试
    uart_init(115200);                              // 串口初始化为115200
    usart2_init(9600);
    usart3_init(115200);
    // uart4_init(9600);
    LED_Init(); // LED端口初始化
    LCD_Init();
    GBK_Lib_Init(); // 硬件GBK字库初始化--(如果使用不带字库的液晶屏版本，此处可以屏蔽，不做字库初始化）
    POINT_COLOR = RED;
    TIM3_Int_Init(49, 7199); // 10Khz的计数频率，计数到50为5ms
    TIM8_PWM_Init();
    TIM_SetCompare1(TIM5, 15);
    // 步进电机1往外，0往里
    /**********************************************************
    ***	位置模式：方向CW，速度1000RPM，加速度0（不使用加减速直接启动），脉冲数3200（16细分下发送3200个脉冲电机转一圈），相对运动
    **********************************************************/
    
    // Emm_V5_Pos_Control(1, 1, 100, 0, 150, 0, 0);
    // delay_ms(1500000);
    // Emm_V5_Pos_Control(1, 0, 30, 0, 15000, 0, 0);
    while (1) {
        if (usart1_flag == true)
         {
            usart1_flag = false;
            if (usart1_rxbuf[0] == '1') {
                Emm_V5_Pos_Control(1, 0, 100, 0, 18000, 0, 0); // 往外
                delay_ms(5000);
                delay_ms(5000);
                delay_ms(5000);
                TIM_SetCompare1(TIM5, 5);
                delay_ms(2000);
                speaker(1);
                delay_ms(5000);
                delay_ms(5000);
                Emm_V5_Pos_Control(1, 1, 100, 0, 18000, 0, 0); // 往里
                printf("1 OK\n");
            } else if (usart1_rxbuf[0] == '3') {
                Emm_V5_Pos_Control(1, 0, 100, 0, 18000, 0, 0); // 往外
                delay_ms(5000);
                delay_ms(5000);
                delay_ms(5000);
                TIM_SetCompare1(TIM5, 25);
                delay_ms(2000);
                speaker(3);
                delay_ms(5000);
                delay_ms(5000);
                Emm_V5_Pos_Control(1, 1, 100, 0, 18000, 0, 0); // 往里
                printf("3 OK!\n");
            }
        }
        if (KEY_Scan(0) == KEY1_PRES && init_flag == false) {//
            measure_init();
            init_flag = true;
        }
        if (init_flag) {
            measure();
        }
        // 调试机械臂

        //  if(usart1_flag == true){
        //      usart1_flag = false;
        //      int position = atoi(usart1_rxbuf);
        //      u8 lcd_display[20] ;
        //      sprintf((char*)lcd_display,"Receive: %d ",position);
        //      Draw_Font16B(16, 180, RED, lcd_display);
        //      if(position>0){
        //          Emm_V5_Pos_Control(1, 0, 100, 0, position, 0, 0);
        //      }else if(position<0){
        //          Emm_V5_Pos_Control(1, 1, 50, 0, abs(position), 0, 0); //-5500
        //      }else{
        //          Emm_V5_Pos_Control(1, 0, 0, 0, 0, 0, 0);
        //      }
        //  }
        //  if(KEY_Scan(0)  == KEY0_PRES){
        //      Emm_V5_Pos_Control(1, 1, 100, 0, 5500, 0, 0); //往外
        //      delay_ms(1000);
        //      count++;
        //      u8 lcd_display[20] ;
        //      sprintf((char*)lcd_display,"count: %d ",count);
        //      Draw_Font16B(16, 150, RED, lcd_display);
        //      if(count %2 == 0){
        //          TIM_SetCompare1(TIM5,5);
        //          speaker(1);
        //      }else{
        //          TIM_SetCompare1(TIM5,25);
        //          speaker(3);
        //      }
        //  }
        //  if (KEY_Scan(0) == KEY1_PRES)
        //  {
        //       Emm_V5_Pos_Control(1, 0, 100, 0, 5500, 0, 0); //往里
        //       delay_ms(1000);
        //      //  TIM_SetCompare1(TIM5,25);
        //      //  delay_ms(1000);
        //      //  speaker(3);
        //  }
    }
}

void speaker(u8 people)
{
    if (people == 1) {
        USART2_SendString(Play1, 6);
    } else if (people == 3) {
        USART2_SendString(Play2, 6);
    }
}
