#include "FreeRTOS.h"
#include "task.h"
#include "event_groups.h"
#include "timers.h" 
#include "supporting_functions.h"

#define mainFIRST_TASK_BIT	( 1UL << 0UL )	// 1 左移0個bit，1
#define mainSECOND_TASK_BIT	( 1UL << 1UL )	// 1 左移1個bit，2
#define mainTHIRD_TASK_BIT	( 1UL << 2UL )	// 1 左移2個bit，4

static void vEventBitSettingTask(void* pvParameters);
static void vEventBitReadingTask(void* pvParameters);


EventGroupHandle_t xEventGroup;

int main(void)
{
	xEventGroup = xEventGroupCreate();		// 建立事件組，所有bit初始為0
	xTaskCreate(vEventBitSettingTask, "BitSetter", 1000, NULL, 1, NULL);
	xTaskCreate(vEventBitReadingTask, "BitReader", 1000, NULL, 2, NULL);
	vTaskStartScheduler();
	for (;; );
	return 0;
}

static void vEventBitSettingTask(void* pvParameters)
{
	const TickType_t xDelay200ms = pdMS_TO_TICKS(200UL), xDontBlock = 0;

	for (;; )
	{
		vTaskDelay(xDelay200ms);
		vPrintString("Bit setting task -\t about to set bit 0.\r\n");
		xEventGroupSetBits(xEventGroup, mainFIRST_TASK_BIT);			// bit 0 = 1
		vTaskDelay(xDelay200ms);
		vPrintString("Bit setting task -\t about to set bit 1.\r\n");
		xEventGroupSetBits(xEventGroup, mainSECOND_TASK_BIT);			// bit 1 = 1
		vTaskDelay(xDelay200ms);
		vPrintString("Bit setting task -\t about to set bit 2.\r\n");
		xEventGroupSetBits(xEventGroup, mainTHIRD_TASK_BIT);			// bit 2 = 1
	}
}

static void vEventBitReadingTask(void* pvParameters)
{
	const EventBits_t xBitsToWaitFor = (mainFIRST_TASK_BIT | mainSECOND_TASK_BIT | mainTHIRD_TASK_BIT);			// 001 | 010 | 100 : 表示3個都要等到都是1才讀取
	EventBits_t xEventGroupValue;

	for (;; )
	{

		xEventGroupValue = xEventGroupWaitBits(			// FreeRTOS內建函式
			xEventGroup,		// 等那些事件組
			xBitsToWaitFor,		// 等那些bit : 0b111
			pdTRUE,				// xClearOnExit：離開時把這些 bit 清回 0
			pdTRUE,				// xWaitForAllBits：要「全部」都是 1 才醒來
			portMAX_DELAY);		// 等待時間


		if ((xEventGroupValue & mainFIRST_TASK_BIT) != 0)			// xEventGroupValue 存還沒清回0之前的值，也就是111，111 & 001 != 0
		{
			vPrintString("Bit reading task -\t event bit 0 was set\r\n");
		}

		if ((xEventGroupValue & mainSECOND_TASK_BIT) != 0)			// 111 & 010 != 0
		{
			vPrintString("Bit reading task -\t event bit 1 was set\r\n");
		}

		if ((xEventGroupValue & mainTHIRD_TASK_BIT) != 0)			// 111 & 100 != 0
		{
			vPrintString("Bit reading task -\t event bit 2 was set\r\n");
		}

		vPrintString("\r\n");
	}
}








