/* FreeRTOS.org includes. */
#include "FreeRTOS.h"
#include "task.h"

/* Demo includes. */
#include "supporting_functions.h"

/* The two task functions. */
void vTask1( void *pvParameters );
void vTask2( void *pvParameters );

TaskHandle_t xTask2Handle = NULL;		// 建立task2的handle			



/*-----------------------------------------------------------*/

int main( void )
{
	/* Create the first task at priority 1.  This time the task parameter is
	not used and is set to NULL.  The task handle is also not used so likewise 
	is also set to NULL. */
	xTaskCreate( vTask1, "Task 1", 1000, NULL, 1, NULL );
          /* The task is created at priority 1 ^. */

	/* Start the scheduler to start the tasks executing. */
	vTaskStartScheduler();	

	/* The following line should never be reached because vTaskStartScheduler() 
	will only return if there was not enough FreeRTOS heap memory available to
	create the Idle and (if configured) Timer tasks.  Heap management, and
	techniques for trapping heap exhaustion, are described in the book text. */
	for( ;; );
	return 0;
}
/*-----------------------------------------------------------*/

void vTask1( void *pvParameters )
{
	UBaseType_t uxPriority;
	uxPriority = uxTaskPriorityGet(NULL);
	for( ;; )
	{
		/* Print out the name of this task. */
		vPrintString( "Task1 is running\r\n" );	

		//作業作答區...
		vTaskDelay(pdMS_TO_TICKS(300));			// 延遲300ms後建立vTask2
		xTaskCreate(vTask2, "Task 2", 1000, NULL, uxPriority + 1, &xTask2Handle);			
		vTaskDelay(pdMS_TO_TICKS(300));			// 再延遲300ms印出task 1 is running
	}
}

/*-----------------------------------------------------------*/

void vTask2( void *pvParameters )		// 印出字串後刪除
{
	vPrintString( "Task2 is running and about to delete itself\r\n" );

	//作業作答區...
	vTaskDelete(NULL);
}
/*-----------------------------------------------------------*/
