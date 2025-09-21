#ifndef __USART_H
#define __USART_H
#include "stdio.h"	
#include "sys.h" 
#include "fifo.h"
//////////////////////////////////////////////////////////////////////////////////	 

//STM32F103ZE核心板
//串口1初始化		   

//********************************************************************************

#define USART_REC_LEN  			200  	//定义最大接收字节数 200
#define EN_USART1_RX 			1		//使能（1）/禁止（0）串口1接收
	  	
extern u8  USART_RX_BUF[USART_REC_LEN]; //接收缓冲,最大USART_REC_LEN个字节.末字节为换行符 
extern u16 USART_RX_STA;         		//接收状态标记	

extern char gm65_buf[100];
extern uint8_t gm65_index;
extern bool gm65_flag;
extern char usart1_rxbuf[100];
extern bool usart1_flag;
extern uint8_t buffer_index;
//如果想串口中断接收，请不要注释以下宏定义
void uart_init(u32 bound);
void usart2_init(u32 bound);
void USART2_SendByte(uint8_t data);
void USART2_SendString(uint8_t *str,uint8_t len);
void usart3_init(u32 bound);
void usart3_SendByte(uint16_t data);
void usart3_SendCmd(__IO uint8_t *cmd, uint8_t len);
void uart4_init(u32 bound);
#endif


