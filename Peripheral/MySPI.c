#include "MySPI.h"

/*初始化nrf24L01的SPI接口*/

void mySPI_Init(void)
{
	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_GPIOC_CLK_ENABLE();
	__HAL_RCC_SPI1_CLK_ENABLE();
	
	
	GPIO_InitTypeDef gpio_init = {0};
	
	__HAL_RCC_GPIOB_CLK_ENABLE();
	
	gpio_init.Pin = SPI_CLK_GPIO_PIN;					//PB3 CLK	
	gpio_init.Mode = SPI_CLK_GPIO_MODE;
	gpio_init.Alternate =  GPIO_AF5_SPI1;				//引脚映射到硬件SPI
	gpio_init.Pull = GPIO_NOPULL;						//推挽输出不需要上拉或下拉，由单片机自行控制
	gpio_init.Speed = SPI_CLK_GPIO_SPEED;
	HAL_GPIO_Init(SPI_CLK_GPIO_PORT, &gpio_init);
	
	gpio_init.Pin = SPI_MISO_GPIO_PIN;					//PB4 MISO
	gpio_init.Mode = SPI_MISO_GPIO_MODE;
	gpio_init.Alternate =  GPIO_AF5_SPI1;				//引脚映射到硬件SPI
	gpio_init.Pull = GPIO_NOPULL;						//输出也可以用作输入
	gpio_init.Speed = SPI_MISO_GPIO_SPEED;
	HAL_GPIO_Init(SPI_MISO_GPIO_PORT, &gpio_init);
	
	gpio_init.Pin = SPI_MOSI_GPIO_PIN;					//PB5 MOSI 	
	gpio_init.Mode = SPI_MOSI_GPIO_MODE;
	gpio_init.Alternate =  GPIO_AF5_SPI1;				//引脚映射到硬件SPI
	gpio_init.Pull = GPIO_NOPULL;						//推挽输出不需要上拉或下拉，由单片机自行控制
	gpio_init.Speed = SPI_MOSI_GPIO_SPEED;
	HAL_GPIO_Init(SPI_MOSI_GPIO_PORT, &gpio_init);
	
	
	gpio_init.Pin = SPI_CSN_GPIO_PIN;					//PB7 CSN
	gpio_init.Mode = SPI_CSN_GPIO_MODE;
	gpio_init.Pull = GPIO_NOPULL;						//普通GPIO推挽输出
	gpio_init.Speed = SPI_CSN_GPIO_SPEED;			
	HAL_GPIO_Init(SPI_CSN_GPIO_PORT, &gpio_init);
	
	
	
	/*配置硬件SPI1*/
	
	__HAL_SPI_DISABLE(&hspi1);
	
	hspi1.Instance = SPI1;
	hspi1.Init.Mode = SPI_MODE_MASTER;										//SPI主机
	hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_32;				//8分频 5.25MHz < 16MHz(NRF晶振的频率)
	hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;									//CPHA = 0 
	hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;								//CPOL = 0
	hspi1.Init.DataSize = SPI_DATASIZE_8BIT;								//8为数据帧
	hspi1.Init.Direction = SPI_DIRECTION_2LINES;							//双向全双工
	hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;									//高位先行
	hspi1.Init.NSS = SPI_NSS_SOFT;											//软件模拟片选
	HAL_SPI_Init(&hspi1);
	
	 __HAL_SPI_ENABLE(&hspi1);                   	   						//使能SPI1
	
	
	SPI_CSN_H();										//片选拉高，表示不选中
	
}


//软件模拟的SPI频率低，肯呢个无法实现正确通信
//uint8_t mySPI_SwapByte(uint8_t Txbyte)
//{
//	uint16_t bit_cnt;
//	for(bit_cnt = 0; bit_cnt < 8; bit_cnt++)
//	{
//		//发送数据
//		if(Txbyte & 0x80) SPI_WritePin_MOSI_H();
//		else SPI_WritePin_MOSI_L();
//		
//		Txbyte <<= 1;
//		
//		//接收数据
//		SPI_SCL_H();
//		if(SPI_ReadBit_MISO())	Txbyte |= 0x01;
//		Delay(0xff);
//	}
//	return Txbyte;//返回的是读取到的数据
//}


