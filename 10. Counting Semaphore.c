#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "supporting_functions.h"

#define mainINTERRUPT_NUMBER 3
#define mainPARKING_SPACES 5

static void vCarArrivalTask(void* pvParameters);
static void vCarDepartureTask(void* pvParameters);
static void vParkingSpaceCounter(void* pvParameters);
static uint32_t ulCarArrivalISR(void);


static void vPrintTask(void* pvParameters);
SemaphoreHandle_t xParkingSpaces;

//停車位計數號誌
QueueHandle_t xPrintQueue;

int main(void)
{
    
    
    //5個停車空位，5個可用
    xParkingSpaces = xSemaphoreCreateCounting(mainPARKING_SPACES, mainPARKING_SPACES);      // 計數值最大值是5，初始值是5
    xPrintQueue = xQueueCreate(10, sizeof(char*));
    if (xParkingSpaces != NULL)
    {

        xTaskCreate(vCarArrivalTask, "CarArrival", 1000, NULL, 2, NULL);
        xTaskCreate(vCarDepartureTask, "CarDeparture", 1000, NULL, 1, NULL);
        xTaskCreate(vParkingSpaceCounter, "ParkingSpaceCounter", 1000, NULL, 1, NULL);

        //設置模擬中斷處理
        vPortSetInterruptHandler(mainINTERRUPT_NUMBER, ulCarArrivalISR);
        vTaskStartScheduler();
    }

    for (;;);
    return 0;
}


static void vCarArrivalTask(void* pvParameters)
{

    for (;;)
    {
        //延遲500毫秒
        vTaskDelay(pdMS_TO_TICKS(500));
        vPrintString("Car Arrival: A car is arriving at the parking lot.\r\n");
        //設置中斷處理函數
        vPortGenerateSimulatedInterrupt(mainINTERRUPT_NUMBER); 
    }
}

static void vCarDepartureTask(void* pvParameters)
{

    for (;;)
    {
        //延遲1500毫秒
        vTaskDelay(pdMS_TO_TICKS(1500));
        if (xSemaphoreGive(xParkingSpaces))         // 歸還一個車位，計數值+1
        {
            vPrintString("Car Departure: A car has left the parking lot.\r\n");
        }
    }
}

static void vParkingSpaceCounter(void* pvParameters)
{
    UBaseType_t uxSpaces;
    for (;;)
    {
        uxSpaces = uxSemaphoreGetCount(xParkingSpaces);     // 讀取計數值 = 剩餘車位
        vPrintStringAndNumber("Parking Space Counter: Spaces available: ", uxSpaces);
        //延遲1秒
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

static uint32_t ulCarArrivalISR(void)       // ISR
{
    // xHigherPriorityTaskWoken參數必須被初始化為pdFALSE
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    char* pcMessage = "Car Arrival ISR: A car has parked.\r\n";

    if (xSemaphoreTakeFromISR(xParkingSpaces, &xHigherPriorityTaskWoken))       // 嘗試拿一個車位，xSemaphoreTakeFromISR 沒有等待時間，拿不到立刻回傳失敗，xHigherPriorityTaskWoken = pdFALSE
    {
        xQueueSendFromISR(xPrintQueue, &pcMessage, &xHigherPriorityTaskWoken);      // 成功，把訊息放進佇列，xHigherPriorityTaskWoken = pdFALSE
    }
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);   // xHigherPriorityTaskWoken是pdTrue的話，ISR 結束後切到高優先級 task
    return 0;
}

static void vPrintTask(void* pvParameters)
{
    char* pcMessageToPrint;
    for (;;)
    {
        if (xQueueReceive(xPrintQueue, &pcMessageToPrint, portMAX_DELAY))
        {
            vPrintString(pcMessageToPrint);
        }
    }
}
