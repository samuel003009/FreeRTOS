#include <stdio.h>
#include <conio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "supporting_functions.h"

static void vSenderTask(void* pvParameters);

SemaphoreHandle_t xMutex;

int main(void)
{

	xMutex = xSemaphoreCreateMutex();			// 建立互斥鎖(Mutex)


	if (xMutex != NULL)
	{

		xTaskCreate(vSenderTask, "Sender1", 1000, (void*)1, 1, NULL);
		xTaskCreate(vSenderTask, "Sender2", 1000, (void*)2, 2, NULL);
		vTaskStartScheduler();
	}

	return 0;
}
static void vSenderTask(void* pvParameters)
{
	const TickType_t xTicksToWait = pdMS_TO_TICKS(10UL);
	int task = (int)pvParameters;


	for (;; )
	{
		xSemaphoreTake(xMutex, xTicksToWait);		// 互斥鎖沒人拿 : 馬上拿到，回傳pdTRUE，鎖被別人拿走 : 進入阻塞狀態等待，最多等10秒
													// 在同一個task裡面take跟give才算mutex，在不同task裡面算semaphore
		printf("Task %d", task);
		for (int i = 0;i < 10;i++)
		{
			if (task == 1)
			{
				printf("*");
			}
			else
			{
				printf("-");
			}
		}
		printf("\n");

		xSemaphoreGive(xMutex);		// 釋放互斥鎖
		vTaskDelay(xTicksToWait);	// sender1 delay，換sender2
	}
}





