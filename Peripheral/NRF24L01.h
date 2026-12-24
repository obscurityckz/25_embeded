#ifndef	__NRF24L01_H
#define __NRF24L01_H

#include "MySPI.h"
#include "NRF24L01_order.h"

//NRF_CE使能脚：在发送和接受的时候都要拉高
#define NRF24L01_CE(GPIO_State)		HAL_GPIO_WritePin(GPIOA, GPIO_PIN_2, (GPIO_PinState)GPIO_State)	//PA2
#define NRF24L01_CE_PORT			GPIOA
#define NRF24L01_CE_PIN				GPIO_PIN_2

//#define NRF24L01_CE(GPIO_State)		HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, (GPIO_PinState)GPIO_State)		//PB6
//#define NRF24L01_CE_PORT				GPIOB
//#define NRF24L01_CE_PIN				GPIO_PIN_6

//NRF_IRQ中断脚
#define NRF24L01_IRQ_Read()						HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_4)								//PC4
#define NRF24L01_IRQ_Write(GPIO_State)			HAL_GPIO_WritePin(GPIOC, GPIO_PIN_4, (GPIO_PinState)GPIO_State)
#define NRF24L01_IRQ_PORT						GPIOC
#define NRF24L01_IRQ_PIN						GPIO_PIN_4

//#define NRF24L01_IRQ_Read()						HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_8)									//PB8
//#define NRF24L01_IRQ_Write(GPIO_State)			HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, (GPIO_PinState)GPIO_State)
//#define NRF24L01_IRQ_PORT							GPIOB
//#define NRF24L01_IRQ_PIN							GPIO_PIN_8



#define RX_PLOAD_WIDTH		32		//有效接收数据宽度
#define TX_PLOAD_WIDTH		32		//有效发送数据宽度

#define TX_ADR_WIDTH 		5
#define RX_ADR_WIDTH 		5

//const uint8_t TX_ADDRESS[TX_ADR_WIDTH]={0x4,0x3,0x2,0x1,0x0}; //发送地址
//const uint8_t RX_ADDRESS[RX_ADR_WIDTH]={0x4,0x4,0x4,0x4,0x4}; //接收地址
///*两个NRF24L01 通信的核心是知道对方的地址（自定义），两个模块的地址可以相同，通常情况下允许不同的地址通道设置完全相同的地址*/



void NRF24L01_Init(void);
uint8_t NRF24L01_Check(void);
uint8_t NRF24L01_TxPacket(uint8_t *TxBuf);
uint8_t NRF24L01_RxPacket(uint8_t *RxBuf);
void NRF24L01_RX_Mode(void);
void NRF24L01_Tx_Mode(void);

#endif
