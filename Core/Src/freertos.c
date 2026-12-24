/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "semphr.h"					//�����ź�����Ҫ��ͷ�ļ�
#include "queue.h"					//����������Ҫ��ͷ�ļ�
#include "NRF24L01.h"
#include <string.h>
#include "main.h"
#include "MyEXTI.h"
#include "user_jy901s.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
//��ʼ����
#define StartTask_Prio				1
#define StartTask_Stack_Depth		128
TaskHandle_t						StartTask_handler;
void StartTask(void *param);

//NRF24L01��������
#define NRF24L01_Task_Prio			2
#define NRF24L01_Stack_Depth		128
TaskHandle_t						NRF24L01Task_handler;
void NRF24L01SendTask(void *param);

//���ƴ���������
#define GestureSensor_Task_Prio			1
#define GestureSensor_Stack_Depth		128
TaskHandle_t 							GestureSensorTask_handler;
void GestureSensorTask(void *param);

//����������
#define GyroAccel_Task_Prio			1
#define GyroAccel_Stack_Depth		128//����������Ķ�ջ�ռ䲻�ܸ�С���������ס
TaskHandle_t						GyroAccel_handler;
void GyroAccelTask(void *param);

//��������
#define testtask_Prio				1
#define testtask_Stack_Depth		128
TaskHandle_t						testtask_handler;
void testtask(void* param);

//SemaphoreHandle_t == QueueHandle_t
SemaphoreHandle_t 			mutex_NRF24L01_handle;		//NRF24L01������Դʹ�û�����

SemaphoreHandle_t 			binsemaphore_adcstart_handle;

SemaphoreHandle_t			binsemaphore_gyro_handle;

QueueHandle_t 			Gesture_handle;				//���ƴ��������о��?
QueueHandle_t 			GyroAccel_handle;			//�����Ǽ��ٶȶ��о��?

typedef struct {
	float gyro_x;							//����������
	float gyro_y;
	float gyro_z;
	
	float accel_x;							//���ٶ�����
	float accel_y;
	float accel_z;
	
	float pitch;//x							//ŷ��������
	float roll; //y
	float yaw;//z
}GyroAccel_t;

typedef struct{								//���ƴ���������
	uint16_t gesture_data[3];
}Gesture_t;



extern uint16_t GestureADC_Multi[3];		//���ƴ����������ݣ�������main.c��

//extern void read_angle(IMU_Data *data);			//��main.c�ж���Ķ�ȡ���ٶȵĺ���?

extern ADC_HandleTypeDef hadc1;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
void float_to_byte(float val, uint8_t byte[4])
{
	uint32_t *ptr = (uint32_t*)&val;
	
	byte[0] = (*ptr >> 0) & 0xff;
	byte[1] = (*ptr >> 8) & 0xff;
	byte[2] = (*ptr >> 16) & 0xff;
	byte[3] = (*ptr >> 24) & 0xff;
}

void uint16_to_byte(uint16_t val, uint8_t byte[2])
{
	uint16_t *ptr = &val;
	
	byte[0] = (*ptr >> 0) & 0xff;
	byte[1] = (*ptr >> 8) & 0xff;
}




/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
char taskBuf[500];
void StartTask(void *param)
{
	taskENTER_CRITICAL();
	
	/*����������*/
	mutex_NRF24L01_handle = xSemaphoreCreateMutex();
	if(mutex_NRF24L01_handle != NULL)
	{
		printf("mutex_NRF24L01_handle�����ɹ�\r\n");
	}
	
	/*������ֵ�ź���ͬ��*/
	binsemaphore_adcstart_handle = xSemaphoreCreateBinary();
	if(binsemaphore_adcstart_handle != NULL)
	{
		printf("binary_gest_handle�����ɹ�\r\n");
		xSemaphoreGive(binsemaphore_adcstart_handle);
	}
	
	
	binsemaphore_gyro_handle = xSemaphoreCreateBinary();
	if(binsemaphore_gyro_handle != NULL)
	{
		printf("binsemaphore_gyro_handle�����ɹ�\r\n");
		xSemaphoreGive(binsemaphore_gyro_handle);
	}
	
	/*������Ϣ����*/
	Gesture_handle = xQueueCreate(1, sizeof(Gesture_t));			//���ƴ��������ݶ��У����г�ԱΪ1�����ݴ�С��Gesture_t
	if(Gesture_handle != NULL)
	{
		printf("Gesture_handle�����ɹ�\r\n");
	}
	
	
	GyroAccel_handle = xQueueCreate(3, sizeof(GyroAccel_t));	//�������������ݶ��У����г�ԱΪ1�����ݴ�С��GyroAccel_t
	if(GyroAccel_handle != NULL)
	{
		printf("GyroAccel_handle�����ɹ�\r\n");
	}
	
	

	
	/*����������*/
	xTaskCreate((TaskFunction_t						) NRF24L01SendTask,																							//����NRF24L01��������
				(char *  							) "NRF24L01SendTask",		
				(configSTACK_DEPTH_TYPE				) NRF24L01_Stack_Depth,
				(void *								) NULL,
				(UBaseType_t						) NRF24L01_Task_Prio,
				(TaskHandle_t *						) &NRF24L01Task_handler
				);
	xTaskCreate(GestureSensorTask, "GestureSensorTask", GestureSensor_Stack_Depth, NULL, GestureSensor_Task_Prio, &GestureSensorTask_handler);					//�������ƴ���������
	xTaskCreate(GyroAccelTask, "GyroAccelTask", GyroAccel_Stack_Depth, NULL, GyroAccel_Task_Prio, &GyroAccel_handler);											//���������Ǽ��ٶȴ���������
	
//	xTaskCreate(testtask, "testtask", testtask_Stack_Depth, NULL, testtask_Prio, &testtask_handler);
	
				
	vTaskList(taskBuf);
	printf("%s\r\n", taskBuf);
				
	vTaskDelete(NULL);//ִ�������������񴴽����ɾ����������?
	
	taskEXIT_CRITICAL();
}


void testtask(void *param)
{
//	IMU_Data jy901s_data;
	
	while(1)
	{
		//��ȡ�����Ǻͼ��ٶ����ݣ�ADC��������DMA�Զ�ת�ˣ�ֱ�Ӵ�ӡ����
//		read_angle(&jy901s_data);
		
		printf("\r\ngesture:%.3f %.3f %.3f\r\n", GestureADC_Multi[0]*3.3/4096, GestureADC_Multi[1]*3.3/4096, GestureADC_Multi[2]*3.3/4096);//��ʰ����������
		
		
		printf("accel:%.3f %.3f %.3f\r\n", IMU1.accx, IMU1.accy, IMU1.accz);	//���ٶ�
		printf("angle:%.3f %.3f %.3f\r\n", IMU1.angx, IMU1.angy, IMU1.angz);		//������
		
		vTaskDelay(pdMS_TO_TICKS(500));
	}
}

/*�����Ƿ�������*/
void NRF24L01_SendData_GyroAccel(GyroAccel_t *gyro)
{
	uint8_t send_buf[32] = {0};
	uint8_t gyro_buf[6][4] = {0};//������
	
	//������
	float_to_byte(gyro->accel_x, gyro_buf[0]);
	float_to_byte(gyro->accel_y, gyro_buf[1]);
	float_to_byte(gyro->accel_z, gyro_buf[2]);
	float_to_byte(gyro->pitch, gyro_buf[3]);
	float_to_byte(gyro->roll, gyro_buf[4]);
	float_to_byte(gyro->yaw, gyro_buf[5]);
	
	//�������?
	send_buf[0] = verify_key;
	send_buf[1] = 0xFF;//��ʼ֡
	memcpy(send_buf + 2, gyro_buf, sizeof(gyro_buf));
	
//	send_buf[0] = 0xFF;//��ʼ֡
//	memcpy(send_buf + 1, gyro_buf, sizeof(gyro_buf));
	
	  if(NRF24L01_TxPacket(send_buf) == TX_OK)
	  {
		  
		 vTaskDelay(pdMS_TO_TICKS(250)); 
//		 printf("verify_key:%#x\r\n", send_buf[0]);
		 printf("\r\nTX_OK\r\n");
	  }
	  else if(NRF24L01_TxPacket(send_buf) == MAX_TX)
	  {
		  vTaskDelay(pdMS_TO_TICKS(500));
//		printf("verify_key:%#x\r\n", send_buf[0]);  
		printf("\r\nMAX_TX\r\n");
	  }
	  else
	  {
		  vTaskDelay(pdMS_TO_TICKS(500));
//		printf("verify_key:%#x\r\n", send_buf[0]);  
		printf("\r\nERR\r\n");
	  }
}

/*���Ʒ�������*/
void NRF24L01_SendData_Gesture(Gesture_t *gest)
{
	uint8_t send_buf[32] = {0};
	uint8_t gest_buf[3][2] = {0};//����
	
	
	//����
	uint16_to_byte(gest->gesture_data[0], gest_buf[0]);
	uint16_to_byte(gest->gesture_data[1], gest_buf[1]);
	uint16_to_byte(gest->gesture_data[2], gest_buf[2]);
	
	//�������?
	send_buf[0] = verify_key;//�����֣������ǿ��ƴ��廹�ǻ�е��
	send_buf[1] = 0xEE;//��ʼ֡
	memcpy(send_buf + 2 , gest_buf, sizeof(gest_buf));
	
//	send_buf[0] = 0xEE;//��ʼ֡
//	memcpy(send_buf + 1 , gest_buf, sizeof(gest_buf));
	
	
	
	  if(NRF24L01_TxPacket(send_buf) == TX_OK)
	  {

		vTaskDelay(pdMS_TO_TICKS(500));
//		printf("verify_key:%#x\r\n", send_buf[0]);
		printf("\r\nTX_OK\r\n");
	  }
	  else if(NRF24L01_TxPacket(send_buf) == MAX_TX)
	  {

		vTaskDelay(pdMS_TO_TICKS(1000));
//		printf("verify_key:%#x\r\n", send_buf[0]);
		printf("\r\nMAX_TX\r\n");
	  }
	  else
	  {

		vTaskDelay(pdMS_TO_TICKS(1000));
//		printf("verify_key:%#x\r\n", send_buf[0]);
		printf("\r\nERR\r\n");
	  }
}

//�ӻ������ȴ�
void NRF24L01SendTask(void *param)
{
	GyroAccel_t gyro;
	Gesture_t gest;
	
	while(1)
	{
		/*��������������*/
		if(xQueueReceive(GyroAccel_handle, &gyro, pdMS_TO_TICKS(10)) == pdTRUE)
			{
				if(xSemaphoreTake(mutex_NRF24L01_handle, 10) == pdTRUE)//һֱ�ȴ���ȡ�����������û�еȵ�˵�������������ռ���������?
				{
					
//					printf("\r\naccel:%.3f %.3f %.3f\r\n", gyro.accel_x, gyro.accel_y, gyro.accel_z);
//					printf("gyro:%.3f %.3f %.3f\r\n", gyro.gyro_x, gyro.gyro_y, gyro.gyro_z);
//					printf("euler angle:%.3f %.3f %.3f\r\n", gyro.pitch, gyro.roll, gyro.yaw);
					
					//��������
					NRF24L01_SendData_GyroAccel(&gyro);
					
					xSemaphoreGive(mutex_NRF24L01_handle);
				}
				
				xSemaphoreGive(binsemaphore_gyro_handle);
			}
			else
			{
				printf("GyroAccel_handle rec err\r\n");
			}
		
		/*�������ƴ���������*/
		if(xQueueReceive(Gesture_handle, &gest, pdMS_TO_TICKS(10)) == pdTRUE)
		{
			if(xSemaphoreTake(mutex_NRF24L01_handle, 10) == pdTRUE)//����������Ӳ�����⼷ռ
			{
				//��������
//				printf("gesture:%.3f %.3f %.3f\r\n", gest.gesture_data[0]*3.3/4096, gest.gesture_data[1]*3.3/4096, gest.gesture_data[2]*3.3/4096);
				
				NRF24L01_SendData_Gesture(&gest);
				
				xSemaphoreGive(mutex_NRF24L01_handle);//�ͷŻ�����
			}
			
			xSemaphoreGive(binsemaphore_adcstart_handle);//�ͷŶ�ֵ�ź�������GestureSensorTask�ȴ���ȡ
			HAL_ADC_Start_DMA(&hadc1, (uint32_t *)GestureADC_Multi, 3);
		}
		else
		{
			printf("Gesture_handle rec err\r\n");
		}
	}
}


//���ƴ�������ȡ����
void GestureSensorTask(void* param)
{
	Gesture_t gest;
	
	while(1)
	{	
		if(xSemaphoreTake(binsemaphore_adcstart_handle, portMAX_DELAY) == pdTRUE)
		{
			
			//��Ӳ����ʼ����ʱ�����DMA�����ݰ���
			gest.gesture_data[0] = GestureADC_Multi[0];//������1
			gest.gesture_data[1] = GestureADC_Multi[1];//������2
			gest.gesture_data[2] = GestureADC_Multi[2];//������3
			
			
			//��ȡ�����е��������ݲ�������������
			if(xQueueSend(Gesture_handle, &gest, 20) == pdPASS)
			{
				HAL_ADC_Stop_DMA(&hadc1);
			}
			else
			{
				printf("Gesture_handle����������\r\n");
				HAL_ADC_Stop_DMA(&hadc1);
			}
		}
		else
		{
			printf("binsemaphore_gyro_handle err\r\n");
		}

		vTaskDelay(pdMS_TO_TICKS(500));//10Hz
	}
}


//�����ǻ�ȡ��������
GyroAccel_t gyro;
void GyroAccelTask(void *param)
{
	
	while(1)
	{
		if(xSemaphoreTake(binsemaphore_gyro_handle, portMAX_DELAY) == pdTRUE)
		{
			//��ȡ����	
			if(IMU1.rx_flag)
			{
				User_Jy901sDataParas();//�������ڽ��������е�����
				
				IMU1.rx_flag = 0;
			}
			
				gyro.accel_x = IMU1.accx;
				gyro.accel_y = IMU1.accy;
				gyro.accel_z = IMU1.accz;
				
				gyro.gyro_x  = IMU1.gyrox;
				gyro.gyro_y  = IMU1.gyroy;
				gyro.gyro_z  = IMU1.gyroz;
				
				gyro.roll    = IMU1.angx;
				gyro.pitch   = IMU1.angy;
				gyro.yaw     = IMU1.angz;
			
			
			//���������Ƿ����?,������ΪpdTRUE
			if(xQueueSend(GyroAccel_handle, &gyro, 20) != pdTRUE)
			{
				printf("GyroAccel_handle�����������ʧ��\r\n");
			}
			
		}
		else
		{
			printf("binsemaphore_adcstart_handle err\r\n");
		}
		
		vTaskDelay(pdMS_TO_TICKS(250));//10Hz
	}
}


/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */
  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
	xTaskCreate(StartTask, "StartTask", StartTask_Stack_Depth, NULL, StartTask_Prio, &StartTask_handler);

	vTaskStartScheduler();
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1);
  }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */
/* USER CODE END Application */

