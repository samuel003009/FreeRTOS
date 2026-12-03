// ---------------- 接線 ----------------
//   RC522      ESP32
//   SDA(SS) →  GPIO5
//   SCK     →  GPIO18
//   MOSI    →  GPIO23
//   MISO    →  GPIO19
//   IRQ        不接
//   GND     →  GND
//   RST     →  GPIO27
//   3.3V    →  3.3V        （只能接 3.3V，接 5V 會燒壞）
//
//   LCD1602
//   GND     →  GND
//   VCC     →  5V（VIN）   （LCD 要 5V 才夠亮、字才看得清楚）
//   SDA     →  GPIO21
//   SCL     →  GPIO22
//
//   綠色 LED（放行）：GPIO25 → 220Ω → LED 長腳，LED 短腳 → GND
//   紅色 LED（已滿）：GPIO26 → 220Ω → LED 長腳，LED 短腳 → GND
//   GPIO4：當作中斷腳，程式自己觸發

#include <SPI.h>
#include <Wire.h>
#include <MFRC522.h>
#include <LiquidCrystal_I2C.h>

#define mainINTERRUPT_PIN   4       // 原本是模擬中斷編號 3，改用 GPIO4 觸發真的中斷
#define mainPARKING_SPACES  5

#define PIN_RC522_SS        5
#define PIN_RC522_RST       27
#define PIN_LCD_SDA         21
#define PIN_LCD_SCL         22
#define PIN_LED_GREEN       25
#define PIN_LED_RED         26
#define GATE_OPEN_MS        2000    // 放行時綠燈亮多久
#define SAME_CARD_MS        2000    // 同一張卡在這段時間內重複刷，視為同一次
#define LCD_ADDR            0x00    // LCD 的 I2C 位址：0 = 自動尋找，也可以直接填 0x27 或 0x3F


typedef struct  // 一台車 = 一張卡
{
    uint8_t uid[10];
    uint8_t uidLen;
    uint32_t enterMs;               // 進場時間
} Car_t;


typedef struct 
{
    uint8_t row;                    
    char text[17];               // 16 個字 + 結尾的 0(因為沒有記錄長度，改成讀到0停下來)
} LcdMsg_t;

static void vCarArrivalTask(void* pvParameters);
static void vCarDepartureTask(void* pvParameters);
static void vParkingSpaceCounter(void* pvParameters);
static void ulCarArrivalISR(void);


static void vPrintTask(void* pvParameters);
static void vLcdTask(void* pvParameters);           

//停車位計數號誌
SemaphoreHandle_t xParkingSpaces;       // 計數號誌，計算剩餘停車位
QueueHandle_t xPrintQueue;              // 列印佇列

QueueHandle_t xDepartureQueue;          // 放一整個車子的struct
QueueHandle_t xLcdQueue;                // 放一整個LCD的struct
TaskHandle_t  xCarArrivalTaskHandle;    // 進場工作的handle
volatile BaseType_t xCarParked;         // 中斷和工作之間傳結果的變數，pdTRUE = 停好了，pdFALSE = 車位已滿

MFRC522 rfid(PIN_RC522_SS, PIN_RC522_RST);
LiquidCrystal_I2C *lcd = NULL;          

// 【RFID】場內的車。只有進場工作會讀寫，所以不用加鎖
static Car_t xParkedCars[mainPARKING_SPACES];     // 紀錄車輛資訊
static int iParkedCount = 0;      // 紀錄現在停了幾台車


static void vPrintString(const char* pcString)
{
    Serial.print(pcString);             // ESP32 的 Serial 內部有鎖，一次呼叫印出的字不會被別的工作切斷，印字之前拿鎖，印字完之後還鎖
}

static void vPrintStringAndNumber(const char* pcString, uint32_t ulValue)
{
    Serial.printf("%s%lu\r\n", pcString, (unsigned long)ulValue);
}

static void generateInterrupt(int pin)      // 自己觸發一個真的硬體中斷
{
    digitalWrite(pin, HIGH);
    digitalWrite(pin, LOW);
}



// 讀卡：有新的卡就回傳 true，卡號放進 pxCar
static bool readCard(Car_t* pxCar)
{
    static uint8_t  lastUid[10];
    static uint8_t  lastLen = 0;
    static uint32_t lastMs = 0;

    if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return false;

    pxCar->uidLen = rfid.uid.size > sizeof(pxCar->uid) ? sizeof(pxCar->uid) : rfid.uid.size;    // 讀到不正常的卡號，不會寫超過限制的10bytes記憶體
    memcpy(pxCar->uid, rfid.uid.uidByte, pxCar->uidLen);
    rfid.PICC_HaltA();                  // 讓這張卡進入休眠，拿開再靠近才會再被讀到
    rfid.PCD_StopCrypto1();

    bool sameCard = (pxCar->uidLen == lastLen && memcmp(pxCar->uid, lastUid, lastLen) == 0 &&
                     millis() - lastMs < SAME_CARD_MS);     // 檢查是不是重複刷卡，卡號長度跟上一張一模一樣，卡號內容跟上一張一模一樣，距離上次讀卡不到2000ms
    lastMs = millis();
    if (sameCard) return false;         // 同一張卡剛刷過，不算
    memcpy(lastUid, pxCar->uid, pxCar->uidLen);     // 比較lastUid跟pxCar->uid前pxCar->uidLen個bytes，完全一樣回傳0，不一樣回傳非0
    lastLen = pxCar->uidLen;
    return true;
}

// 這張卡在不在場內，在的話回傳位置，不在回傳 -1
static int findParkedCar(const Car_t* pxCar)
{
    for (int i = 0; i < iParkedCount; i++)
        if (xParkedCars[i].uidLen == pxCar->uidLen &&
            memcmp(xParkedCars[i].uid, pxCar->uid, pxCar->uidLen) == 0) return i;
    return -1;
}

// 完整卡號，給 Serial 用，例如 "A3:1F:5C:07"
static void uidToStr(const Car_t* pxCar, char* out, size_t outSize)
{
    size_t pos = 0;     // 記住下一個字要寫在out的第幾格
    out[0] = 0;
    for (uint8_t i = 0; i < pxCar->uidLen; i++)
    {
        int n = snprintf(out + pos, outSize - pos, i ? ":%02X" : "%02X", pxCar->uid[i]);      // snprintf(寫入位置, 剩餘空間, 格式, 數值)，n : 這段字有幾個字元
        if (n < 0 || (size_t)n >= outSize - pos) { out[pos] = 0; break; }   // n >= outSize - pos : 檢查是否超過剩餘空間
        pos += n;
    }
}

// 短卡號，給 LCD 用：最後 4 個位元組、不加冒號
static void uidToShort(const Car_t* pxCar, char* out)
{
    uint8_t start = pxCar->uidLen > 4 ? pxCar->uidLen - 4 : 0;
    out[0] = 0;
    for (uint8_t i = start; i < pxCar->uidLen; i++)
        sprintf(out + (i - start) * 2, "%02X", pxCar->uid[i]);
}

// 送一行字給 LCD 工作（超過 16 個字會被切掉；LCD 只能顯示英文、數字和符號）
static void lcdSend(uint8_t row, const char* fmt, ...)
{
    LcdMsg_t xMsg;
    xMsg.row = row;
    va_list ap;             // 宣告一個參數清單變數，用來找到...的參數
    va_start(ap, fmt);      // 讓 ap 指向 fmt 後面的第一個參數
    vsnprintf(xMsg.text, sizeof(xMsg.text), fmt, ap);     // 照著 fmt 的格式，從 ap 一個一個取出參數，排成文字
    va_end(ap);       // 用完後收尾
    xQueueSend(xLcdQueue, &xMsg, pdMS_TO_TICKS(100));     // 送進佇列
}

// 放行：綠燈亮一段時間
static void openGate(void)
{
    digitalWrite(PIN_LED_GREEN, HIGH);
    vTaskDelay(pdMS_TO_TICKS(GATE_OPEN_MS));
    digitalWrite(PIN_LED_GREEN, LOW);
}

// 拒絕：紅燈閃三下
static void denyEntry(void)
{
    for (int i = 0; i < 3; i++) {
        digitalWrite(PIN_LED_RED, HIGH);
        vTaskDelay(pdMS_TO_TICKS(200));
        digitalWrite(PIN_LED_RED, LOW);
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

// 在 I2C 上找 LCD 轉接板：PCF8574 是 0x20~0x27
static uint8_t findLcdAddress(void)
{
    for (uint8_t a = 0x20; a <= 0x3F; a++) {
        if (a > 0x27 && a < 0x38) continue;
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) return a;
    }
    return 0;
}

void setup()
{
    Serial.begin(115200);
    delay(300);
    vPrintString("\r\n===== ESP32 RFID Parking Lot =====\r\n");

    pinMode(PIN_LED_GREEN, OUTPUT);
    pinMode(PIN_LED_RED, OUTPUT);

    SPI.begin();
    rfid.PCD_Init();
    byte version = rfid.PCD_ReadRegister(MFRC522::VersionReg);    // RC522版本
    if (version == 0x00 || version == 0xFF)
        Serial.printf("找不到 RC522(版本暫存器 = 0x%02X)，請檢查接線和 3.3V 電源\r\n", version);
    else
        Serial.printf("RC522 就緒，晶片版本 0x%02X\r\n", version);

    Wire.begin(PIN_LCD_SDA, PIN_LCD_SCL);
    uint8_t lcdAddr = LCD_ADDR ? LCD_ADDR : findLcdAddress();
    if (lcdAddr) {
        lcd = new LiquidCrystal_I2C(lcdAddr, 16, 2);
        lcd->init();
        lcd->backlight();
        lcd->clear();
        Serial.printf("LCD 就緒，I2C 位址 0x%02X\r\n", lcdAddr);
    } else {
        Serial.printf("找不到 LCD\r\n");
    }

    //5個停車空位，5個可用
    xParkingSpaces = xSemaphoreCreateCounting(mainPARKING_SPACES, mainPARKING_SPACES);
    xPrintQueue = xQueueCreate(10, sizeof(char*));
    xDepartureQueue = xQueueCreate(5, sizeof(Car_t));       // 【RFID】
    xLcdQueue = xQueueCreate(8, sizeof(LcdMsg_t));          // 【新增】
    if (xParkingSpaces != NULL && xPrintQueue != NULL && xDepartureQueue != NULL && xLcdQueue != NULL)
    {
        //設置中斷處理
        pinMode(mainINTERRUPT_PIN, OUTPUT);
        digitalWrite(mainINTERRUPT_PIN, LOW);
        attachInterrupt(digitalPinToInterrupt(mainINTERRUPT_PIN), ulCarArrivalISR, RISING);   // 當 digitalPinToInterrupt(mainINTERRUPT_PIN) 出現上升緣時，執行 ulCarArrivalISR

        lcdSend(1, "Please tap card");

        // Esp32堆疊單位是 byte：原本 1000 word × 4 = 4000 byte
        xTaskCreate(vCarArrivalTask, "CarArrival", 4000, NULL, 2, &xCarArrivalTaskHandle);
        xTaskCreate(vCarDepartureTask, "CarDeparture", 4000, NULL, 1, NULL);
        xTaskCreate(vParkingSpaceCounter, "ParkingSpaceCounter", 4000, NULL, 1, NULL);
        xTaskCreate(vPrintTask, "Print", 4000, NULL, 3, NULL);  
        xTaskCreate(vLcdTask, "LCD", 4000, NULL, 1, NULL);       

        // Esp32 不用呼叫 vTaskStartScheduler()
    }
    else
    {
        vPrintString("記憶體不足，無法建立號誌或佇列\r\n");
    }
}

void loop()
{
    vTaskDelay(portMAX_DELAY);          // 工作都交給上面的 task，loop 不用做事
}

// 車子進來
static void vCarArrivalTask(void* pvParameters)
{
    Car_t xCar;
    char cUid[32];
    char cShort[9];
    char cBuffer[100];

    for (;;)
    {
        // 每 50 毫秒看一次有沒有人刷卡
        vTaskDelay(pdMS_TO_TICKS(50));
        if (!readCard(&xCar)) continue;
        uidToStr(&xCar, cUid, sizeof(cUid));
        uidToShort(&xCar, cShort);

        // 這張卡已經在場內 → 是要出場，從清單拿掉，交給 vCarDepartureTask
        int i = findParkedCar(&xCar);
        if (i >= 0)
        {
            xCar.enterMs = xParkedCars[i].enterMs;
            xParkedCars[i] = xParkedCars[iParkedCount - 1];     // 用最後一台車蓋掉原本的
            iParkedCount--;
            xQueueSend(xDepartureQueue, &xCar, portMAX_DELAY);
            continue;
        }

        snprintf(cBuffer, sizeof(cBuffer),
                 "Car Arrival: A car is arriving at the parking lot. [Card %s]\r\n", cUid);
        vPrintString(cBuffer);
        generateInterrupt(mainINTERRUPT_PIN);   //觸發中斷

        // 等中斷處理完，看有沒有拿到車位
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100)) == 0)    // ulTaskNotifyTake : 讓一個工作進入睡眠，等另外一個工作或中斷通知他再起來 
        {
            vPrintString("錯誤：中斷沒有觸發\r\n");
            continue;
        }
        if (xCarParked && iParkedCount < mainPARKING_SPACES)    // xCarParked : 中斷寫入的結果，iParkedCount < mainPARKING_SPACES : 避免車子數量過多
        {
            xCar.enterMs = millis();            // millis() : 開機到現在的秒數
            xParkedCars[iParkedCount] = xCar;   // 放到最後面
            iParkedCount++;
            lcdSend(1, "IN  %s", cShort);
            openGate();
        }
        else
        {
            lcdSend(1, "FULL! %s", cShort);
            denyEntry();
        }
    }
}

// 車子出去
static void vCarDepartureTask(void* pvParameters)
{
    Car_t xCar;
    char cUid[32];
    char cShort[9];
    char cBuffer[100];

    for (;;)
    {
        xQueueReceive(xDepartureQueue, &xCar, portMAX_DELAY);
        if (xSemaphoreGive(xParkingSpaces))
        {
            unsigned long ulStay = (millis() - xCar.enterMs) / 1000;
            uidToStr(&xCar, cUid, sizeof(cUid));
            uidToShort(&xCar, cShort);
            snprintf(cBuffer, sizeof(cBuffer),
                     "Car Departure: A car has left the parking lot. [Card %s, %lu s]\r\n", cUid, ulStay);
            vPrintString(cBuffer);
            if (ulStay < 100) lcdSend(1, "OUT %s %lus", cShort, ulStay);        // LCD 一行只有 16 格
            else              lcdSend(1, "OUT %s %lum", cShort, ulStay / 60);   // 停太久改用分鐘
            openGate();
        }
    }
}

static void vParkingSpaceCounter(void* pvParameters)
{
    UBaseType_t uxSpaces;
    for (;;)
    {
        uxSpaces = uxSemaphoreGetCount(xParkingSpaces);
        vPrintStringAndNumber("Parking Space Counter: Spaces available: ", uxSpaces);
        if (uxSpaces > 0)
            lcdSend(0, "Spaces: %u/%d", (unsigned)uxSpaces, mainPARKING_SPACES);
        else
            lcdSend(0, "Spaces: 0/%d FULL", mainPARKING_SPACES);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

static void IRAM_ATTR ulCarArrivalISR(void)   // IRAM_ATTR : 讓程式可以放在記憶體內，讓程式可以最快執行
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;    // xHigherPriorityTaskWoken : 這次中斷裡，有沒有叫醒一個優先權比被打斷的那個工作還高的工作，參數必須被初始化為pdFALSE
    const char* pcMessage = "Car Arrival ISR: A car has parked.\r\n";
    const char* pcFullMessage = "Car Arrival ISR: The parking lot is full!\r\n";   

    if (xSemaphoreTakeFromISR(xParkingSpaces, &xHigherPriorityTaskWoken))   // 號誌 > 0， 還有空位
    {
        xCarParked = pdTRUE;
        xQueueSendFromISR(xPrintQueue, &pcMessage, &xHigherPriorityTaskWoken);
    }
    else        // 號誌 = 0，沒有位置
    {
        // 原本車位滿了什麼都不說
        xCarParked = pdFALSE;
        xQueueSendFromISR(xPrintQueue, &pcFullMessage, &xHigherPriorityTaskWoken);
    }
  
    vTaskNotifyGiveFromISR(xCarArrivalTaskHandle, &xHigherPriorityTaskWoken);   // 叫醒正在等結果的進場工作
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);       // 決定要不要切換工作
}

static void vPrintTask(void* pvParameters)
{
    const char* pcMessageToPrint;
    for (;;)
    {
        if (xQueueReceive(xPrintQueue, &pcMessageToPrint, portMAX_DELAY))
        {
            vPrintString(pcMessageToPrint);
        }
    }
}


static void vLcdTask(void* pvParameters)
{
    LcdMsg_t xMsg;
    char cShown[2][17] = { "", "" };    // 畫面上目前的字
    char cLine[17];

    for (;;)
    {
        if (xQueueReceive(xLcdQueue, &xMsg, portMAX_DELAY))
        {
            snprintf(cLine, sizeof(cLine), "%-16.16s", xMsg.text);   // 補空白到 16 個字，蓋掉舊的字
            if (lcd == NULL || strcmp(cLine, cShown[xMsg.row]) == 0) continue;   // 沒接 LCD 或字沒變就不寫
            strcpy(cShown[xMsg.row], cLine);
            lcd->setCursor(0, xMsg.row);    // lcd在前面有宣告成指標
            lcd->print(cLine);
        }
    }
}
