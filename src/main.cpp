#include <Arduino.h>
#include "finger.h"
#include "verification.h"
#include "gps.h"
#include <atomic>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/timers.h>
#include <freertos/semphr.h>

#define mainQUEUE_SEND_TASK_PRIORITY (tskIDLE_PRIORITY + 3)
#define mainQUEUE_RECEIVE_TASK_PRIORITY (tskIDLE_PRIORITY + 2)
#define mainQUEUE_SEND_PERIOD_MS pdMS_TO_TICKS(10) // fs=100hz -> Ts=10ms Period at which the acquisition task checks the FIFO
#define mainQUEUE_LENGTH (100)                     // number of raw ppg measurement the queue can hold
#define mainSOFTWARE_TIMER_PERIOD_MS pdMS_TO_TICKS(1000)

static void vExampleTimerCallback(TimerHandle_t xTimer);

static void prvSetupHardware(void);
static void prvQueueSendTask(void *pvParameters);
static void prvQueueReceiveTask(void *pvParameters);
static QueueHandle_t xQueue = NULL;

namespace PPG = finger;

static TimerHandle_t xExampleSoftwareTimer = NULL;
static TaskHandle_t xMonitorTask = NULL;
static std::atomic<uint32_t> ulCountOfItemsReceivedOnQueue{0};

const bool verificationMode = true;
const bool GPSon = true;

static TaskHandle_t xSendTaskHandle = NULL;
static TaskHandle_t xReceiveTaskHandle = NULL;

void setup()
{
  prvSetupHardware();

  xQueue = xQueueCreate(mainQUEUE_LENGTH, sizeof(uint32_t)); // allocate memory for 100 elements of 4 bytes each

  if (xQueue == NULL)
  {
    Serial.println("Queue creation failed");
    for (;;)
    {
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }
  Serial.println("Queue created");

  BaseType_t xResult;

  // create queue receive task
  xResult = xTaskCreate(prvQueueReceiveTask, "PPG_RX", 4096, NULL, mainQUEUE_RECEIVE_TASK_PRIORITY, &xReceiveTaskHandle);
  if (xResult != pdPASS)
  {
    Serial.println("Receive task creation failed");
    return;
  }

  // create queue send task
  xResult = xTaskCreate(prvQueueSendTask, "PPG_TX", 4096, NULL, mainQUEUE_SEND_TASK_PRIORITY, &xSendTaskHandle);
  if (xResult != pdPASS)
  {
    Serial.println("Send task creation failed");
    return;
  }

  xMonitorTask = xTaskGetCurrentTaskHandle();

  // creating the software timer

  xExampleSoftwareTimer = xTimerCreate("SamplingTimer", mainSOFTWARE_TIMER_PERIOD_MS, pdTRUE, NULL, vExampleTimerCallback);

  if (xTimerStart(xExampleSoftwareTimer, 0) != pdPASS)
  {
    Serial.println("Timer start failed");
    return;
  }
  Serial.println("Software timer started");
}

void loop()
{
  ulTaskNotifyTake(pdTRUE, portMAX_DELAY); // waiting for software timer notificaiton

  uint32_t sampleCount = ulCountOfItemsReceivedOnQueue.exchange(0); // retrieve the measurement count and reset counter

  UBaseType_t txStack = uxTaskGetStackHighWaterMark(xSendTaskHandle);
  UBaseType_t rxStack = uxTaskGetStackHighWaterMark(xReceiveTaskHandle);

  size_t freeHeap = xPortGetFreeHeapSize();

  Serial.print("TX stack remaining : ");
  Serial.println(txStack);
  Serial.print("RX stack remaining : ");
  Serial.println(rxStack);
  Serial.print("heap remaining : ");
  Serial.println(freeHeap);

  Serial.println("Samples processed : ");
  Serial.println(sampleCount);
}

static void prvSetupHardware(void)
{
  Serial.begin(115200);
  PPG::begin();
}

static void prvQueueSendTask(void *pvParameters)
{
  TickType_t xNextWakeTime;
  uint32_t sample;
  // initializing
  xNextWakeTime = xTaskGetTickCount();

  for (;;)
  {
    vTaskDelayUntil(&xNextWakeTime, mainQUEUE_SEND_PERIOD_MS); // wait til next acquisition period
    while (PPG::ReadSample(sample))
    {
      xQueueSend(xQueue, &sample, 0);
    }
  }
}

static void prvQueueReceiveTask(void *pvParameters)
{
  uint32_t receivedSample = 0;

  for (;;)
  {
    xQueueReceive(xQueue, &receivedSample, portMAX_DELAY);
    PPG::ProcessSample(receivedSample);
    ulCountOfItemsReceivedOnQueue++;
  }
}

static void vExampleTimerCallback(TimerHandle_t xTimer)
{
  // Notify the monitoring task every second
  xTaskNotifyGive(xMonitorTask);
}