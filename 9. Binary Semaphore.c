#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "supporting_functions.h"
#define mainINTERRUPT_NUMBER	3
static void vHandlerTask(void* pvParameters);
static void vPeriodicTask(void* pvParameters);
static uint32_t ulExampleInterruptHandler(void);

SemaphoreHandle_t xBinarySemaphore;		// 信號量的Handle

int main(void)
{

	xBinarySemaphore = xSemaphoreCreateBinary();			// 建立2進位訊號量，0 : 目前沒有事情要處理，1 : 有事情要處理
	if (xBinarySemaphore != NULL)
	{
		xTaskCreate(vHandlerTask, "Handler", 1000, NULL, 3, NULL);
		xTaskCreate(vPeriodicTask, "Periodic", 1000, NULL, 1, NULL);
		vPortSetInterruptHandler(mainINTERRUPT_NUMBER, ulExampleInterruptHandler);			// 把3號中斷跟ISR綁在一起，3號中斷就會執行 ulExampleInterruptHandler

		vTaskStartScheduler();
	}

	for (;; );
	return 0;
}

static void vHandlerTask(void* pvParameters)
{

	for (;; )
	{


		//作業作答區1: 取得信號量
		xSemaphoreTake(xBinarySemaphore, portMAX_DELAY);			// 嘗試取得信號量，返回pdPASS(1) : 取得信號量，返回pdFALSE(0) : 取得失敗，portMAX_DELAY : 取得不到信號量最大阻塞時間
		vPrintString("Handler task - Processing event.\r\n");
	}
}

static void vPeriodicTask(void* pvParameters)
{



	for (;; )
	{

		//作業作答區2: 阻塞500ms直到再次產生中斷(使用Delay函數)
		vTaskDelay(pdMS_TO_TICKS(500));
		vPrintString("Periodic task - About to generate an interrupt.\r\n");
		vPortGenerateSimulatedInterrupt(mainINTERRUPT_NUMBER);				// 軟體觸發3號中斷，程式跳到ISR執行
		vPrintString("Periodic task - Interrupt generated.\r\n\r\n\r\n");
	}
}

static uint32_t ulExampleInterruptHandler(void)				// ISR
{
	BaseType_t xHigherPriorityTaskWoken;

	xHigherPriorityTaskWoken = pdFALSE;			// 紀錄是否喚醒優先級更高的任務，xHigherPriorityTaskWoken : 有較高優先級的任務處於就緒狀態，自動執行較高優先權的任務

	//作業作答區3: 解除任務阻塞
	xSemaphoreGiveFromISR(xBinarySemaphore,&xHigherPriorityTaskWoken);				// 給出信號量，該訊號量會導致一個比目前任務優先權更高的任務解除阻塞，把變數xHigherPriorityTaskWoken變成pdTrue(1)，讓vHandlerTask解除阻塞
	portYIELD_FROM_ISR(xHigherPriorityTaskWoken);			// xHigherPriorityTaskWoken = pdTRUE，這行會要求在ISR結束時切換任務
}