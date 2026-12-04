# FreeRTOS_Parking-Lot-Simulation


## 開發環境

| 項目 | 說明 |
|---|---|
| RTOS | FreeRTOS Kernel |
| 平台 | FreeRTOS Windows 模擬器（Win32-simulator-MSVC） |
| IDE | Visual Studio |
| 語言 | C |


Windows 模擬器的 tick 頻率為 1000 Hz，1 tick = 1 ms。



---

## 1. Task Create

建立兩個任務 `vTask1`、`vTask2`，各自用空迴圈延遲後印出訊息

- 兩個任務的優先級都是 0，與 Idle task 相同
- 優先級相同時，排程器用**time slicing**輪流執行它們，所以兩行訊息交替出現

## 2. MultiTask

兩個任務共用同一個任務函式 `vTaskFunction`，用 `xTaskCreate` 的第 4 個參數傳入不同字串，決定各自要印的內容

- Task 1、Task 2 優先級都是 1，一樣輪流執行
- 說明一份任務函式可以建立多個任務實例

## 3. Priority

Task 1 優先級 1、Task 2 優先級 2，任務改用 `vTaskDelay(250ms)` 延遲，不再用空迴圈

- 高優先級任務進入**阻塞狀態**時，低優先級任務才有機會執行
- 如果高優先級任務從不阻塞，低優先級任務會一直跑不到（飢餓）。

## 4. Idle Task Hook

實作空閒鉤子函式 `vApplicationIdleHook`，每次 Idle task 執行時讓計數器 `Count` 加 1

- 兩個任務用 `vTaskDelayUntil` 每 250 ms 執行一次，印出任務名稱與目前的 `Count`
- `vTaskDelayUntil` 以上次喚醒時間為基準計算下次時間，週期比 `vTaskDelay` 更精準
- `Count` 增加的量反映 CPU 空閒了多久

## 5. Priority Set

在執行中動態建立與刪除任務。

- Task 1（優先級 1）用 `uxTaskPriorityGet(NULL)` 取得自己的優先級，延遲 300 ms 後建立優先級 +1 的 Task 2
- Task 2 優先級較高，建立後立刻搶占 Task 1，印出訊息後呼叫 `vTaskDelete(NULL)` 刪除自己
- 被刪除任務的記憶體由 Idle task 回收

```
Task1 is running
Task2 is running and about to delete itself
Task1 is running
...
```

## 6. Queue

兩個 Sender 任務把 0～9 的亂數放進佇列，Receiver 任務取出資料並計算目前的平均值

- 佇列長度 5，元素型態 `int32_t`
- Receiver 優先級（2）高於 Sender（1）。每次有資料送進來就立刻被讀走，所以佇列不會累積資料
- Receiver 使用 100 ms 的等待時間，逾時會印出 `Could not receive from the queue.`

```
Reciever Task : Received number :  7
Current average :  4
```

## 7. Queue Set

建立 3 個佇列並加入同一個佇列集合（Queue Set），Receiver 用一個呼叫同時等待 3 個佇列

| 任務 | 週期 | 送到 |
|---|---|---|
| vSenderTask1 | 100 ms | xQueue1 |
| vSenderTask2 | 200 ms | xQueue2 |
| vSenderTask3 | 200 ms | xQueue3 |

- `xQueueSelectFromSet` 回傳「哪個佇列有資料」，再從那個佇列 `xQueueReceive` 取出字串印出

## 8. Counter

使用自動重載的軟體計時器（Software Timer），並在每次回呼時延長週期

- 計時器初始週期 1 ms，用計時器 ID 記錄目前的週期
- 每次回呼：週期 +1，用 `xTimerChangePeriod` 套用新週期，並印出目前的 tick
- 週期超過 50 ms 後呼叫 `xTimerStop` 停止，印出 `Timer Stop`

## 9. Binary Semaphore

用二進位信號量實作**延遲中斷處理**：ISR 只負責通知，實際工作交給任務

- `vPeriodicTask`（優先級 1）每 500 ms 觸發一次模擬中斷
- ISR 呼叫 `xSemaphoreGiveFromISR` 喚醒 `vHandlerTask`
- Handler 優先級較高，`xHigherPriorityTaskWoken` 被設為 `pdTRUE`，`portYIELD_FROM_ISR` 讓 ISR 一結束就切到 Handler

```
Periodic task - About to generate an interrupt.
Handler task - Processing event.
Periodic task - Interrupt generated.
```

## 10. Counting Semaphore

模擬一座有 **5 個車位**的停車場：車輛到達時透過模擬中斷佔用車位，車輛離開時歸還車位，並定期顯示剩餘車位。

### 系統架構

```
vCarArrivalTask ──觸發 3 號中斷──► ulCarArrivalISR ──Take──┐
   (每 500 ms)                                             │
                                                           ▼
vCarDepartureTask ──────────────Give──────────────► xParkingSpaces
   (每 1500 ms)                                    計數信號量 (0~5)
                                                           │
vParkingSpaceCounter ───────uxSemaphoreGetCount────────────┘
   (每 1000 ms)
```

計數信號量的計數值就代表**剩餘車位數**：

| 動作 | 信號量操作 | 計數值 |
|---|---|---|
| 車輛停入 | `xSemaphoreTakeFromISR` | −1 |
| 車輛離開 | `xSemaphoreGive` | +1 |
| 客滿 | Take 失敗 | 維持 0 |
| 全空 | Give 失敗 | 維持 5 |

## 11. Mutex

兩個任務共用同一個任務函式，搶同一把互斥鎖來保護螢幕輸出。

- Sender1（優先級 1）印 `*`，Sender2（優先級 2）印 `-`，每次一個字元一個字元印出一整行。
- 拿到 mutex 的任務印完整行才釋放，所以兩個任務的字不會混在同一行。
- 互斥鎖的 Take 與 Give 必須由**同一個任務**執行。FreeRTOS mutex 具備**優先級繼承**，可降低優先級反轉的影響。

```
Task 2----------
Task 1**********
Task 2----------
...
```

## 12. Gate Keeper Task

用 Gatekeeper 任務作為螢幕輸出的**唯一擁有者**，取代 mutex。

- 3 個列印任務和 tick hook 都把字串指標送進 `xPrintQueue`，只有 `prvStdioGatekeeperTask` 會呼叫 `printf`。
- 沒有使用鎖，所以不會發生優先級反轉或死鎖。
- `vApplicationTickHook` 每個 tick 被呼叫一次，自行計數到 200（每 200 ms）時用 `xQueueSendToFrontFromISR` 把訊息插到佇列最前面。

```
Task 3 ////////////////////////////////////////////////////
Task 2 ----------------------------------------------------
Task 1 ****************************************************
Message printed from the tick hook interrupt ##############
Message printed from the tick hook interrupt ##############
...
```

三個列印任務在同一個 tick 醒來，依優先級送出，所以固定是 3 → 2 → 1。tick hook 在每 500 ms 內送 2.5 次，因此兩組之間交替出現 2 行和 3 行。

## 13. Event Group

用事件組讓一個任務等待**多個事件全部完成**。

- 定義 3 個事件位：bit 0、bit 1、bit 2。
- `vEventBitSettingTask` 每 200 ms 依序設定 bit 0、1、2。
- `vEventBitReadingTask` 呼叫 `xEventGroupWaitBits` 等待 `0b111`：
  - `xWaitForAllBits = pdTRUE`：3 個 bit 全部為 1 才醒來（AND）。
  - `xClearOnExit = pdTRUE`：醒來時清除這些 bit，下一輪重新等待。
- 回傳值是**清除前**的事件組值，所以仍能用 `&` 判斷每個 bit。

```
Bit setting task -	 about to set bit 0.
Bit setting task -	 about to set bit 1.
Bit setting task -	 about to set bit 2.
Bit reading task -	 event bit 0 was set
Bit reading task -	 event bit 1 was set
Bit reading task -	 event bit 2 was set
```

---

## Parking Lot Simulation

把停車場模擬移植到 **ESP32 實體硬體**：用 **RFID 卡片**代表車輛，刷卡進場、再刷一次出場。系統用 **LCD1602** 顯示剩餘車位，用 **LED** 表示放行或客滿

一張卡 = 一台車，停車場共 **5 個車位**

### 硬體

| 元件 | 用途 |
|---|---|
| ESP32 | 主控板，內建 FreeRTOS |
| RC522 RFID 讀卡模組 | 讀取卡號，判斷進場或出場 |
| LCD1602（I2C 轉接板） | 顯示剩餘車位與進出場訊息 |
| 綠色 LED + 220Ω 電阻 | 放行（亮 2 秒） |
| 紅色 LED + 220Ω 電阻 | 客滿（閃 3 下） |

### 進場流程

1. `vCarArrivalTask` 每 50 ms 檢查一次有沒有新卡。同一張卡 2 秒內重複刷只算一次。
2. 卡號**不在場內清單**時判定為進場：印出 `Car Arrival` 訊息，對 GPIO4 輸出一個脈衝觸發硬體中斷。
3. `ulCarArrivalISR` 呼叫 `xSemaphoreTakeFromISR`：
   - **成功**（有空位）：`xCarParked = pdTRUE`，送出 `A car has parked.`
   - **失敗**（客滿）：`xCarParked = pdFALSE`，送出 `The parking lot is full!`
4. ISR 用 `vTaskNotifyGiveFromISR` 叫醒正在 `ulTaskNotifyTake` 等待的 `vCarArrivalTask`。
5. `vCarArrivalTask` 依 `xCarParked` 處理結果：
   - 有車位：記錄卡號與進場時間，LCD 顯示 `IN  卡號`，**綠燈亮 2 秒**。
   - 客滿：LCD 顯示 `FULL! 卡號`，**紅燈閃 3 下**。

### 出場流程

1. 卡號**已在場內清單**時判定為出場：`vCarArrivalTask` 把它從清單移除，把整個 `Car_t`（含進場時間）送進 `xDepartureQueue`。
2. `vCarDepartureTask` 收到後 `xSemaphoreGive` 歸還車位，計算停車時間。
3. Serial 印出卡號與停車秒數，LCD 顯示 `OUT 卡號 停車時間`（超過 100 秒改用分鐘），**綠燈亮 2 秒**。

