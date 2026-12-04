#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

void vApplicationTickHook(void);
static void prvPrintTask(void* pvParameters);
static void prvStdioGatekeeperTask(void* pvParameters);
QueueHandle_t xPrintQueue;

static char* pcStringsToPrint[] =
{
	"Task 1 ****************************************************\r\n",
	"Task 2 ----------------------------------------------------\r\n",
	"Message printed from the tick hook interrupt ##############\r\n",
	"Task 3 ////////////////////////////////////////////////////\r\n"
};

int main(void)
{
	xPrintQueue = xQueueCreate(5, sizeof(char*));

	if (xPrintQueue != NULL)
	{

		xTaskCreate(prvPrintTask, "Print1", 1000, (void*)0, 1, NULL);
		xTaskCreate(prvPrintTask, "Print2", 1000, (void*)1, 2, NULL);
		xTaskCreate(prvPrintTask, "Print3", 1000, (void*)3, 3, NULL);

		xTaskCreate(prvStdioGatekeeperTask, "Gatekeeper", 1000, NULL, 0, NULL);

		vTaskStartScheduler();
	}

	for (;; );
}

static void prvStdioGatekeeperTask(void* pvParameters)			// 從佇列拿然後印，佇列沒東西就阻塞等待
{
	char* pcMessageToPrint;

	for (;; )
	{
		xQueueReceive(xPrintQueue, &pcMessageToPrint, portMAX_DELAY);		// 佇列沒東西就阻塞等待
		printf("%s", pcMessageToPrint);			// 拿到字串位置就印出
		fflush(stdout);				// 立刻顯示到螢幕
	}
}

static void prvPrintTask(void* pvParameters)			// 把字串放到佇列尾端
{
	int iIndexToString;
	//const TickType_t xMaxBlockTimeTicks = 0x20;
	const TickType_t xDelay500ms = pdMS_TO_TICKS(500);

	iIndexToString = (int)pvParameters;

	for (;; )
	{
		xQueueSendToBack(xPrintQueue, &(pcStringsToPrint[iIndexToString]), 0);		// 把字串放到佇列尾端
		vTaskDelay(xDelay500ms);
	}
}

void vApplicationTickHook(void)			// 每個tick(1ms)會觸發一次中斷，只要 FreeRTOSConfig.h 裡 configUSE_TICK_HOOK 設成 1，每次 tick 中斷都會呼叫這個函式，vApplicationTickHook這個名稱由FressRtos規定，不屬於ISR
{
	static int iCount = 0;
	BaseType_t xHigherPriorityTaskWoken = pdFALSE;

	iCount++;
	if (iCount >= 200)
	{
		xQueueSendToFrontFromISR(xPrintQueue, &(pcStringsToPrint[2]), &xHigherPriorityTaskWoken);		// 把訊息放到佇列最前面，下次Gatekeeper會先印她
		iCount = 0;

		portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
	}
}


void vAssertCalled(unsigned long ulLine, const char* const pcFileName)		// FreeRTOS 內部檢查（configASSERT）發現錯誤時呼叫，讓程式停住方便除錯 (Windows 模擬器專案的 FreeRTOSConfig.h 要求一定要有的函式)
{
	taskDISABLE_INTERRUPTS();
	for (;; );
}

void vApplicationMallocFailedHook(void)			// 記憶體配置失敗時呼叫，例如建立 task 時記憶體不夠 (Windows 模擬器專案的 FreeRTOSConfig.h 要求一定要有的函式)
{
	vAssertCalled(__LINE__, __FILE__);
}