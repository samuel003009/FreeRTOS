#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "supporting_functions.h"

static void vSenderTask(void* pvParameters);
static void vReceiverTask(void* pvParameters);
QueueHandle_t xQueue;			// queue的handle，宣告成全域變數

int main(void)
{
	xQueue = xQueueCreate(5, sizeof(int32_t));		// queue最多存5筆，每筆大小int32_t

	if (xQueue != NULL)
	{

		xTaskCreate(vSenderTask, "Sender1", 1000, (void*)100, 1, NULL);			// vSenderTask : 任務函式，"Sender1" : 任務名稱，1000 : 堆疊大小，(void*)100 : 任務參數，1 : 優先權，NULL : 任務的handle，若要使用handle填入位置
		xTaskCreate(vSenderTask, "Sender2", 1000, (void*)200, 1, NULL);
		xTaskCreate(vReceiverTask, "Receiver", 1000, NULL, 2, NULL);
		vTaskStartScheduler();
	}
	else
	{

	}

	for (;; );
	return 0;
}

static void vSenderTask(void* pvParameters)
{
	int32_t lValueToSend;			// 只初始化一次，剩下執行for迴圈
	BaseType_t xStatus;

	
	for (;; )
	{
		lValueToSend = rand() % 10;			// 產生0-9
		xStatus = xQueueSendToBack(xQueue, &lValueToSend, 0);		// 放進佇列尾端，xQueue : handle，&lValueToSend : 傳變數位置，0 : 阻塞時間0，佇列時間滿了不等待
		if (xStatus != pdPASS)
		{
			vPrintString("Could not send to the queue.\r\n");
		}
	}
}

static void vReceiverTask(void* pvParameters)
{
	int32_t lReceivedValue;
	BaseType_t xStatus;
	const TickType_t xTicksToWait = pdMS_TO_TICKS(100UL);

	int32_t sum = 0;
	int32_t count = 0;
	int32_t average = 0;

	for (;; )
	{

		if (uxQueueMessagesWaiting(xQueue) != 0)
		{
			vPrintString("Queue should have been empty!\r\n");
		}

		xStatus = xQueueReceive(xQueue, &lReceivedValue, xTicksToWait);			// 從佇列讀取一個元素，收到的元素從佇列中刪除，xQueue : 佇列handle，&lReceivedValue : 取出來的資料存放位置，xTicksToWait : 佇列是空的最多等多久

		if (xStatus == pdPASS)
		{
			
			count++;
			sum += lReceivedValue;		// 算總和
			average = sum / count;		// 算平均
			vPrintStringAndNumber("Reciever Task : Received number : ", lReceivedValue);
			vPrintStringAndNumber("Current average : ", average);
		}
		else
		{
			vPrintString("Could not receive from the queue.\r\n");
		}
	}
}