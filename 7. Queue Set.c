#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "supporting_functions.h"

void vSenderTask1( void *pvParameters );
void vSenderTask2( void *pvParameters );
void vSenderTask3( void* pvParameters);
void vReceiverTask( void *pvParameters );

/*-----------------------------------------------------------*/

static QueueHandle_t xQueue1 = NULL, xQueue2 = NULL;
static QueueSetHandle_t xQueueSet = NULL;

static QueueHandle_t xQueue3 = NULL;

int main( void )
{

    xQueue1 = xQueueCreate( 1, sizeof( char * ) );		// 3個佇列
	xQueue2 = xQueueCreate( 1, sizeof( char * ) );

	xQueue3 = xQueueCreate(1, sizeof(char*));			

	xQueueSet = xQueueCreateSet( 1 * 3 );				// 佇列集合

	xQueueAddToSet( xQueue1, xQueueSet );				// 把3個佇列加入集合
	xQueueAddToSet( xQueue2, xQueueSet );
	xQueueAddToSet(xQueue3, xQueueSet);

	xTaskCreate( vSenderTask1, "Sender1", 1000, NULL, 1, NULL );
	xTaskCreate( vSenderTask2, "Sender2", 1000, NULL, 1, NULL );
	xTaskCreate( vSenderTask3, "Sender3", 1000, NULL, 1, NULL);
	xTaskCreate( vReceiverTask, "Receiver", 1000, NULL, 2, NULL );

	vTaskStartScheduler();

	for( ;; );
	return 0;
}
/*-----------------------------------------------------------*/

static void vSenderTask1( void *pvParameters )
{
const TickType_t xBlockTime = pdMS_TO_TICKS( 100 );
const char * const pcMessage = "Message from vSenderTask1\r\n";


	for( ;; )
	{

		vTaskDelay( xBlockTime );
		xQueueSend( xQueue1, &pcMessage, 0 );			// 把自己的字串指標送進自己的佇列
	}
}
/*-----------------------------------------------------------*/

static void vSenderTask2( void *pvParameters )
{
const TickType_t xBlockTime = pdMS_TO_TICKS( 200 );
const char * const pcMessage = "Message from vSenderTask2\r\n";


	for( ;; )
	{

		vTaskDelay( xBlockTime );
		xQueueSend( xQueue2, &pcMessage, 0 );
	}
}
/*-----------------------------------------------------------*/

static void vSenderTask3(void* pvParameters)
{
	const TickType_t xBlockTime = pdMS_TO_TICKS(200);
	const char* const pcMessage = "Message from vSenderTask3\r\n";


	for (;; )
	{

		vTaskDelay(xBlockTime);
		xQueueSend(xQueue3, &pcMessage, 0);
	}
}
/*-----------------------------------------------------------*/

static void vReceiverTask( void *pvParameters )
{
QueueHandle_t xQueueThatContainsData;
char *pcReceivedString;


	for( ;; )
	{

		xQueueThatContainsData = ( QueueHandle_t ) xQueueSelectFromSet( xQueueSet, portMAX_DELAY );			// xQueueSelectFromSet : 等待集合中任何一個佇列有資料，( QueueHandle_t ) : 轉換成通用型別， xQueueSet : 要等待的集合，portMAX_DELAY : 無限期等待
		xQueueReceive( xQueueThatContainsData, &pcReceivedString, 0 );			// 從佇列中取出資料
		vPrintString( pcReceivedString );
	}
}