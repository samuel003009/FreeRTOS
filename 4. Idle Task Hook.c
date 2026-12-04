#include "FreeRTOS.h"
#include "task.h"
#include "supporting_functions.h"

void vTaskFunction(void* pvParameters);
const char* pcTextForTask1 = "Task 1 running\r\n";
const char* pcTextForTask2 = "Task 2 running\r\n";
static uint32_t Count = 0;



int main(void)
{

	xTaskCreate(vTaskFunction, "Task 1", 1000, (void*)pcTextForTask1, 1, NULL);
	xTaskCreate(vTaskFunction, "Task 2", 1000, (void*)pcTextForTask2, 2, NULL);

	vTaskStartScheduler();
	for (;; );
	return 0;
}
void vTaskFunction(void* pvParameters)
{
	//作業部分
	const TickType_t xDelay250ms = pdMS_TO_TICKS(250);
	char* pcTaskName;
	TickType_t xLastWakeTime;

	xLastWakeTime = xTaskGetTickCount();			// 紀錄現在的tick
	pcTaskName = (char*)pvParameters;

	for (;; )			// 每250ms執行一次
	{
		
		//作業部分
		vPrintStringAndNumber(pcTaskName,Count);			// 印出task name
		vTaskDelayUntil(&xLastWakeTime,xDelay250ms);				// 在這個tick上增加250ms，計算下次執行時間
	}
}

//空閒鉤子函數(作業部分)
void vApplicationIdleHook(void)			// 核心自動呼叫
{
	Count++;
}
