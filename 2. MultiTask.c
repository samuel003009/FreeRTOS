#include "FreeRTOS.h"
#include "task.h"
#include "supporting_functions.h"
#define mainDELAY_LOOP_COUNT		( 0xffffff )

void vTaskFunction( void *pvParameters );

const char *pcTextForTask1 = "Task 1 is running\r\n";
const char *pcTextForTask2 = "Task 2 is running\r\n";

int main( void )
{
	
	xTaskCreate(vTaskFunction,"Task 1",	1000, (void*)pcTextForTask1, 1,	NULL );		// vTaskFunction : 任務要執行的函式，Task1 : 任務名稱，1000 : 堆疊大小，(void*)pcTextForTask1 : 字串位址，1 : 優先權(數字大的優先)，NULL : 取得任務handle(不需要)			
	//請在這創建與Task1相同優先級的Task2
	xTaskCreate(vTaskFunction,"Task 2", 1000, (void*)pcTextForTask2, 1, NULL);

	vTaskStartScheduler();	

	for( ;; );
	return 0;
}

void vTaskFunction( void *pvParameters )
{
char *pcTaskName;
volatile uint32_t ul;

	pcTaskName = ( char * ) pvParameters;


	for( ;; )
	{
	
		vPrintString( pcTaskName );

		for( ul = 0; ul < mainDELAY_LOOP_COUNT; ul++ )
		{
			
		}
	}
}


