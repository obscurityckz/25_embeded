#include "NRF24L01.h"
#include <stdio.h>



uint8_t DUMMY = NOP;
uint16_t timeout;
/*两个NRF24L01 通信的核心是知道对方的地址（自定义），两个模块的地址可以相同，通常情况下允许不同的地址通道设置完全相同的地址*/

void NRF24L01_Init(void)
{
	mySPI_Init();
	
	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_GPIOC_CLK_ENABLE();
	
	
	__HAL_RCC_GPIOB_CLK_ENABLE();
	
	GPIO_InitTypeDef gpio_initstruct = {0};
	gpio_initstruct.Pin = NRF24L01_IRQ_PIN;
	gpio_initstruct.Mode = GPIO_MODE_INPUT;							//IRQ引脚作为接受引脚需要上拉固定电平，中断产生的时候会被拉低
	gpio_initstruct.Pull = GPIO_PULLUP;					
	gpio_initstruct.Speed = GPIO_SPEED_FREQ_HIGH;
	HAL_GPIO_Init(NRF24L01_IRQ_PORT, &gpio_initstruct);				//NRF24L01_IRQ 
	
	gpio_initstruct.Pin = NRF24L01_IRQ_PIN;
	gpio_initstruct.Mode = GPIO_MODE_OUTPUT_PP;
	gpio_initstruct.Pull = GPIO_NOPULL;
	gpio_initstruct.Speed = GPIO_SPEED_FREQ_HIGH;
	HAL_GPIO_Init(NRF24L01_CE_PORT, &gpio_initstruct);				//NRF24L01_CE 

	NRF24L01_CE(0);
}

uint8_t SPI1_SwapWord(uint8_t txdata)
{
	uint8_t rxdata;
	
	HAL_SPI_TransmitReceive(&hspi1, &txdata, &rxdata, 1, 0x10);
	
	return rxdata;
}

//写寄存器
uint8_t NRF24L01_Write_Reg(uint8_t reg_addr, uint8_t val)
{
	uint8_t state;
	
	SPI_CSN_L();	
	
	state = SPI1_SwapWord(reg_addr);//发送寄存器地址，接收状态寄存器的状态
	
	SPI1_SwapWord(val);//写入寄存器的值，不需要接收
	
	SPI_CSN_H();
	
	return state;
}

//读寄存器
uint8_t NRF24L01_Read_Reg(uint8_t reg_addr)
{
	uint8_t reg_val;
	
	SPI_CSN_L();

	SPI1_SwapWord(reg_addr);
	
	reg_val = SPI1_SwapWord(DUMMY);
	
	SPI_CSN_H();
	
	return reg_val;
}

//读数据
uint8_t NRF24L01_Read_Buf(uint8_t reg_addr, uint8_t *ucBuf, uint8_t ucBuf_len)
{
	uint8_t state;
	uint8_t	cnt;
	
	SPI_CSN_L();
	
	
	state = SPI1_SwapWord(reg_addr);//确认发送地址，接收状态，0x2710指超出时间的次数为10000次发送
	
	printf("NRF24L01_Read_Buf state: %#x\r\n", state);//正确寄存器状态：0xe0
	
	for(cnt = 0; cnt < ucBuf_len; cnt++)
	{
		ucBuf[cnt] = SPI1_SwapWord(DUMMY);//接收数据，发送空数据
	}

	
	SPI_CSN_H();
	
	return state;
}

//写数据
uint8_t NRF24L01_Write_Buf(uint8_t reg_addr, uint8_t *ucBuf, uint8_t ucBuf_len)
{
	uint8_t state;
	uint8_t	cnt;
	
	SPI_CSN_L();
	
	state = SPI1_SwapWord(reg_addr);//确认发送地址，接收状态
	
	printf("NRF24L01_Write_Buf state :%#x\r\n", state);//正确寄存器状态：0xe0
	
	for(cnt = 0; cnt < ucBuf_len; cnt++)
	{				
		SPI1_SwapWord(*ucBuf++);//发送数据，不需要接收数据
	}

	
	SPI_CSN_H();
	
	return state;
}


//NRF24L01自检
uint8_t NRF24L01_Check(void)
{
	uint8_t buf[5] = {0xa5, 0xa5, 0xa5, 0xa5, 0xa5};
	uint8_t buf1[5];
	uint8_t i;
	
	NRF24L01_Write_Buf(NRF_WRITE_REG+TX_ADDR, buf, sizeof(buf));
	NRF24L01_Read_Buf(TX_ADDR, buf1, sizeof(buf1));
	
	for(i = 0; i < sizeof(buf1); i++)
	{
		if(buf1[i] != 0xa5) break;
	}
	
	printf("NRF24L01_Check i:%d\r\n", i);
	
	if(i != sizeof(buf1))//检测错误
		return 1;
	
	return 0;			//检测到L01
}


//发送数据
uint8_t NRF24L01_TxPacket(uint8_t *TxBuf)
{
	uint8_t state;
	
	NRF24L01_CE(0);
	
	NRF24L01_Write_Buf(WR_TX_PLOAD, TxBuf, TX_PLOAD_WIDTH);//写数据到TXBUF， 发送的是固定字节长度：32，否则无法正常填充TXFIFO
	
	NRF24L01_CE(1);//启动发送
	

	while(NRF24L01_IRQ_Read() != 0) //等待发送完成
	{
		if(timeout > 500)
		{
			timeout = 0;
			break;
		}
	}
	
	state = NRF24L01_Read_Reg(STATUS);//读取状态寄存器的值

	
	NRF24L01_Write_Reg(NRF_WRITE_REG+STATUS, state);//清除TX_DS或者MAX_RX中断标志

	
	if(state & MAX_TX)//当达到最大重发次数
	{

		NRF24L01_Write_Reg(FLUSH_TX, 0xff);//清除TX FIFO寄存器
		return MAX_TX;
	}
	
	if(state & TX_OK)//发送完成
	{

		return TX_OK;
	}
	
//printf("STATUS: %#x\r\n", state);
	
	return 0xff;//发送失败
}

//发送端地址
const uint8_t TX_ADDRESS[TX_ADR_WIDTH]={0x4,0x4,0x4,0x4,0x4}; 		//发送地址,注意发送的通道是第几个
const uint8_t RX_ADDRESS_P0[RX_ADR_WIDTH]={0x4,0x4,0x4,0x4,0x4}; 	//发送使能地址，通道0接收ACK信号的地址

//const uint8_t RX_ADDRESS[RX_ADR_WIDTH] = {0};//接收地址，和发送的接收使能通道P0区分开，六个接收通道接收的地址是不一样的，每一个都要和发送端的地址对应起来


//发送模式设置
//该函数初始化NRF24L01到TX模式
//设置TX地址,写TX数据宽度,设置RX自动应答的地址,填充TX发送数据,选择RF频道,波特率和LNA HCURR
//PWR_UP,CRC使能
//当CE变高后,即进入RX模式,并可以接收数据了		   
//CE为高大于10us,则启动发送.	 
void NRF24L01_Tx_Mode(void)
{														 
	NRF24L01_CE(0);
	
  	NRF24L01_Write_Buf(NRF_WRITE_REG+TX_ADDR,(uint8_t*)TX_ADDRESS,TX_ADR_WIDTH);//写TX节点地址 
  	NRF24L01_Write_Buf(NRF_WRITE_REG+RX_ADDR_P0,(uint8_t*)RX_ADDRESS_P0,RX_ADR_WIDTH); //设置TX节点地址,主要为了使能ACK	  

  	NRF24L01_Write_Reg(NRF_WRITE_REG+EN_AA,0x01);     //使能通道0的自动应答    
  	NRF24L01_Write_Reg(NRF_WRITE_REG+EN_RXADDR,0x01); //使能通道0的接收地址  
  	NRF24L01_Write_Reg(NRF_WRITE_REG+SETUP_RETR,0x1a);//设置自动重发间隔时间:500us + 86us;最大自动重发次数:10次
  	NRF24L01_Write_Reg(NRF_WRITE_REG+RF_CH,40);       //设置RF通道为40
  	NRF24L01_Write_Reg(NRF_WRITE_REG+RF_SETUP,0x0f);  //设置TX发射参数,0db增益,2Mbps,低噪声增益开启   不要改参数,接收端和发送端的发射参数要保持一致
  	NRF24L01_Write_Reg(NRF_WRITE_REG+CONFIG,0x0e);    //配置基本工作模式的参数;PWR_UP,EN_CRC,16BIT_CRC,接收模式,开启所有中断
	
	NRF24L01_CE(1);//CE为高,10us后启动发送
}


//接收数据
uint8_t NRF24L01_RxPacket(uint8_t *RxBuf)
{
	uint8_t state;
	
	//NRF24L01_CE(1);//启动接收
	
	state = NRF24L01_Read_Reg(STATUS);
	
	NRF24L01_Write_Reg(NRF_WRITE_REG+STATUS, state);
	
	if(state & RX_OK)
	{
		NRF24L01_Read_Buf(RD_RX_PLOAD, RxBuf, RX_PLOAD_WIDTH);
		NRF24L01_Write_Reg(FLUSH_RX, 0xff);
		return 0;
	}
	return 1;
}

//接收模式设置
//void NRF24L01_RX_Mode(void)
//{
//	NRF24L01_CE(0);	  
//	
//  	NRF24L01_Write_Buf(NRF_WRITE_REG+RX_ADDR_P0,(uint8_t *)RX_ADDRESS, RX_ADR_WIDTH);				//写RX节点地址
//	  
//  	NRF24L01_Write_Reg(NRF_WRITE_REG+EN_AA, 0x01);    												//使能通道0的自动应答    
//  	NRF24L01_Write_Reg(NRF_WRITE_REG+EN_RXADDR, 0x01);												//使能通道0的接收地址  	 
//  	NRF24L01_Write_Reg(NRF_WRITE_REG+RF_CH, 40);	     											//设置RF通信频率		  
//  	NRF24L01_Write_Reg(NRF_WRITE_REG+RX_PW_P0, RX_PLOAD_WIDTH);										//选择通道0的有效数据宽度 	    
//  	NRF24L01_Write_Reg(NRF_WRITE_REG+RF_SETUP, 0x0f);												//设置TX发射参数,0db增益,2Mbps,低噪声增益开启   
//  	NRF24L01_Write_Reg(NRF_WRITE_REG+CONFIG,  0x0f);												//配置基本工作模式的参数;PWR_UP,EN_CRC,16BIT_CRC,接收模式，开启所有中断 
//	
//  	NRF24L01_CE(1); //CE为高,进入接收模式 
//}







