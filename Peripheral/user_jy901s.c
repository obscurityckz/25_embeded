#include "user_jy901s.h"

extern DMA_HandleTypeDef hdma_usart2_rx;
#define USART_IMU1_HUSART huart2
#define USART_IMU1_HDMA_RX hdma_usart2_rx

USART_IMU_TYPEDEF IMU1;

#define CALIBRATION_SAMPLES 200  // 校准采样次数
#define CALIBRATION_DELAY 5      // 采样间隔(ms)

static CalibrationState calibration_state = CALIBRATION_IDLE;
static uint16_t calibration_count = 0;
static float angle_offset = 0.0f;  // 角度偏移量

/* 陀螺仪校准函数 */
void GyroCalibration(void)
{
    switch (calibration_state) {
        case CALIBRATION_IDLE:
            // 开始校准
            calibration_count = 0;
            angle_offset = 0.0f;
            calibration_state = CALIBRATION_COLLECTING;
            break;
            
        case CALIBRATION_COLLECTING:
            // 采集角度数据
            angle_offset += IMU1.angz;
            calibration_count++;
            
            if (calibration_count >= CALIBRATION_SAMPLES) {
                // 计算平均偏移量
                angle_offset /= CALIBRATION_SAMPLES;
                calibration_state = CALIBRATION_COMPLETE;
                
                // 应用偏移量，将当前角度设为0度
                IMU1.angz -= angle_offset;
            }
            break;
            
        case CALIBRATION_COMPLETE:
            // 校准完成，无需操作
            break;
    }
}

/**
重新配置串口波特率
！！！！！！！！！！根据机器人上实际安装型号选择：_IMU_JY60/_IMU_JY61/_IMU_JY62！！！！！！！！！！！！！
两轮平衡车一般使用JY62，其余车型使用JY60
**/
void User_Jy901sInit(void)
{       
  IMU1.angz = 0;  
	__HAL_UART_ENABLE_IT(&USART_IMU1_HUSART, UART_IT_IDLE);         
	HAL_UART_Receive_DMA(&USART_IMU1_HUSART, (uint8_t*)IMU1.usart_rx_buf, USART_IMU_RX_SIZE);   
// 等待传感器稳定
  HAL_Delay(500);
  // 开始陀螺仪校准
  calibration_state = CALIBRATION_IDLE;
  while (calibration_state != CALIBRATION_COMPLETE) {
      // 等待IMU数据更新
      if (IMU1.rx_data_len > 0) {
          GyroCalibration();
      }
      HAL_Delay(CALIBRATION_DELAY);
  }	
}

/**
串口空闲中断服务函数（接收到字符串后触发该中断）
**/
void User_Jy901sIRQHandler(void)
{
	if(RESET != __HAL_UART_GET_FLAG(&USART_IMU1_HUSART, UART_FLAG_IDLE))   
	{
		__HAL_UART_CLEAR_IDLEFLAG(&USART_IMU1_HUSART);    		
		HAL_UART_DMAStop(&USART_IMU1_HUSART);    
		
    IMU1.rx_data_len  = USART_IMU_RX_SIZE - __HAL_DMA_GET_COUNTER(&USART_IMU1_HDMA_RX);//获取接收到的字符串长度  
		
		
		IMU1.rx_flag = 1;//标志位
	
		HAL_UART_Receive_DMA(&USART_IMU1_HUSART, (uint8_t*)IMU1.usart_rx_buf, USART_IMU_RX_SIZE);
	}
}

void USART2_IRQHandler(void)
{
	User_Jy901sIRQHandler();
  HAL_UART_IRQHandler(&huart2);
	

	
}

/**
根据约定的串口通信协议内容解析各接收参数
**/
void User_Jy901sDataParas(void)
{
	uint8_t i = 0,j = 0;
	uint8_t sum = 0;
	float temp_ang = 0;
	float ang_z_temp = 0;
//	float ang_z_derta = 0;
//	static float ang_z_last = 0;
	
	for(i=0;i<IMU1.rx_data_len;i++)
	{
		if((IMU1.usart_rx_buf[i] == 0x55) && (IMU1.usart_rx_buf[i+1] == 0x51))//acc data
		{
			sum = 0;
			for(j=i;j<i+10;j++)
			{
				sum += IMU1.usart_rx_buf[j];
			}
			if(sum == IMU1.usart_rx_buf[j])
			{
				/*attention:"<<" priority is lower than "|" !!!!!!!!!!!!!!!!!!!!!!!!!!!!!*/
				IMU1.accx = ((int16_t)(IMU1.usart_rx_buf[i+3]<<8) | IMU1.usart_rx_buf[i+2])/32768.0f*16;//g
				IMU1.accy = ((int16_t)(IMU1.usart_rx_buf[i+5]<<8) | IMU1.usart_rx_buf[i+4])/32768.0f*16;//g
				IMU1.accz = ((int16_t)(IMU1.usart_rx_buf[i+7]<<8) | IMU1.usart_rx_buf[i+6])/32768.0*16;//g
				IMU1.temper = ((int16_t)(IMU1.usart_rx_buf[i+9]<<8) | IMU1.usart_rx_buf[i+8])/340.0+36.53;//°C				
			}
			else;	
			i = j;	
		}
		else if((IMU1.usart_rx_buf[i] == 0x55) && (IMU1.usart_rx_buf[i+1] == 0x52))//gyro data
		{
			sum = 0;
			for(j=i;j<i+10;j++)
			{
				sum += IMU1.usart_rx_buf[j];
			}
			if(sum == IMU1.usart_rx_buf[j])
			{
				/*attention:"<<" priority is lower than "|" !!!!!!!!!!!!!!!!!!!!!!!!!!!!!*/
				IMU1.gyrox = ((int16_t)(IMU1.usart_rx_buf[i+3]<<8) | IMU1.usart_rx_buf[i+2])/32768.0f*2000;//°/s
				IMU1.gyroy = ((int16_t)(IMU1.usart_rx_buf[i+5]<<8) | IMU1.usart_rx_buf[i+4])/32768.0f*2000;//°/s
				IMU1.gyroz = ((int16_t)(IMU1.usart_rx_buf[i+7]<<8) | IMU1.usart_rx_buf[i+6])/32768.0f*2000;//°/s	
			}
			else;
			i = j;
		}
		else if((IMU1.usart_rx_buf[i] == 0x55) && (IMU1.usart_rx_buf[i+1] == 0x53))//ang data
		{
			sum = 0;
			for(j=i;j<i+10;j++)
			{
				sum += IMU1.usart_rx_buf[j];
			}
			if(sum == IMU1.usart_rx_buf[j])
			{
				/*attention:"<<" priority is lower than "|" !!!!!!!!!!!!!!!!!!!!!!!!!!!!!*/
				temp_ang = ((int16_t)(IMU1.usart_rx_buf[i+3]<<8) | IMU1.usart_rx_buf[i+2])/32768.0f*180;//0~360°
				IMU1.angx = (temp_ang>180)?(temp_ang-360):temp_ang;//-180~180°
				temp_ang = ((int16_t)(IMU1.usart_rx_buf[i+5]<<8) | IMU1.usart_rx_buf[i+4])/32768.0f*180;//0~360°
				IMU1.angy = (temp_ang>180)?(temp_ang-360):temp_ang;//-180~180°
        temp_ang = ((int16_t)(IMU1.usart_rx_buf[i+7]<<8) | IMU1.usart_rx_buf[i+6])/32768.0f*180;//0~360°
				ang_z_temp = (temp_ang>180)?(temp_ang-360):temp_ang;//-180~180°
        
				IMU1.angz = ang_z_temp;
				
				//为使偏航角范围连续，做如下处理
//				ang_z_derta = ang_z_temp - ang_z_last;//角度增量
//				if(ang_z_derta > 180)
//					ang_z_derta -= 360;
//				else if(ang_z_derta < -180)
//					ang_z_derta += 360;
//				ang_z_last = ang_z_temp;
				
				
//				IMU1.angz += ang_z_derta;//角度增量的积分即角度。
				
				
//				IMU1.womiga = ang_z_derta*200;//角速度：deg/s（可直接使用陀螺仪数据代替）		
			}
			else;
			i = j;
		}
	}
}


