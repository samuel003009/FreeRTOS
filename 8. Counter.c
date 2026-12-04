
/* Standard includes. */
#include <conio.h>

/* FreeRTOS.org includes. */
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"

/* Demo includes. */
#include "supporting_functions.h"

#define mainINITIAL_PERIOD_MS pdMS_TO_TICKS( 1 )         // 初始週期為1ms
#define mainFINAL_PERIOD_MS pdMS_TO_TICKS( 50 )          // 結束週期為50ms



static void prvTimerCallback(TimerHandle_t xTimer);

int main(void)
{
    TimerHandle_t xAutoReloadTimer;
    BaseType_t xTimer2Started;


    /* 創建自動重載軟體計時器，將控制代碼儲存在 xAutoReloadTimer 中 */
    xAutoReloadTimer = xTimerCreate("AutoReload",           // "AutoReload" : 計時器的名稱， mainINITIAL_PERIOD_MS : 計時器的週期，pdTrue : 到期後自動重新開始計時，(void*)mainINITIAL_PERIOD_MS : 計時器ID，prvTimeCallback : 到期後要呼叫的函數
        mainINITIAL_PERIOD_MS,
        pdTRUE,
        (void*)mainINITIAL_PERIOD_MS,   
        /* 同時使用 prvTimerCallback() 作為兩個計時器的回呼函式 */
        prvTimerCallback);

    /* 檢查軟體計時器是否已成功創建。 */
    if (xAutoReloadTimer != NULL)
    {
        /* 啟動軟體計時器，阻塞時間設為 0（無阻塞時間）。目前調度器尚未啟動，
        因此這裡指定的任何阻塞時間將被忽略。 */
        xTimer2Started = xTimerStart(xAutoReloadTimer, 0);          // 啟動計時器
        /* xTimerStart() 的實現會使用計時器命令佇列，若佇列已滿則 xTimerStart() 將失敗。
        計時器服務任務在調度器啟動後才會建立，因此所有發送到命令佇列的命令將會保留
        直到調度器啟動後才執行。檢查兩次對 xTimerStart() 的調用是否都成功。 */
        if (xTimer2Started == pdPASS)
        {
            /* 啟動調度器。 */
            vTaskStartScheduler();
        }
    }

    /* 這行程式碼永遠不應被執行到。 */
    for (;; );
}

static void prvTimerCallback(TimerHandle_t xTimer)
{
    TickType_t xTimeNow;
    uint32_t ulPeriodMs;
    
    ulPeriodMs = (uint32_t)pvTimerGetTimerID(xTimer);         // 讀出目前次數
    
    if (ulPeriodMs > mainFINAL_PERIOD_MS)       // ulPeriodMs > 50，停止
    {
        xTimerStop(xTimer, 0);
        vPrintString("Timer Stop");
    }
    else
    {
        ulPeriodMs++;         // 次數+1
        vTimerSetTimerID(xTimer, (void*)ulPeriodMs);      // 把次數寫回去

        xTimerChangePeriod(xTimer, ulPeriodMs, 0);       // 改變計數器週期，xTimer : 要改變的計數器，ulPeriodMs : 新的週期，0 : 阻塞時間

        xTimeNow = xTaskGetTickCount();     // 取得當前的 tick 值 
        vPrintStringAndNumber("Auto-reload timer callback executing", xTimeNow);

    }
    
}