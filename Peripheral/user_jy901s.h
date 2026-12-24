#ifndef _USER_IMU_H
#define _USER_IMU_H
#include "usart.h" 

#define USART_IMU_TX_SIZE	20
#define USART_IMU_RX_SIZE	100
typedef struct
{
	uint8_t usart_tx_buf[USART_IMU_TX_SIZE];
	uint8_t usart_rx_buf[USART_IMU_RX_SIZE];				
	uint8_t rx_data_len;
	uint8_t rx_flag;
	float accx;
	float accy;
	float accz;
	float gyrox;
	float gyroy;
	float gyroz;
	float angx;
	float angy;
	float angz;
	float temper;
}USART_IMU_TYPEDEF;
extern USART_IMU_TYPEDEF IMU1;

void User_Jy901sInit(void);
void User_Jy901sIRQHandler(void);
void User_Jy901sDataParas(void);

typedef enum {
    CALIBRATION_IDLE,
    CALIBRATION_COLLECTING,
    CALIBRATION_COMPLETE
} CalibrationState;

#endif
