/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  *
  * Task 3+4 on FreeRTOS (used when APP_USE_RTOS is defined in main.c).
  *
  * Three tasks, highest priority first:
  *   Control     every <= 10 ms   inputs, crossing logic, lights (SPI3)
  *   Brightness  every 50 ms      potentiometer to LED PWM (ADC1, TIM3)
  *   Display     every 100 ms     remaining times on the OLED (SPI2)
  *
  * Every traffic delay is a FreeRTOS software timer. The logic asks for a
  * timer to start or stop (DelayTimer); Control carries that out with
  * osTimerStart/osTimerStop. When a timer runs out, its callback sets that
  * timer's event flag on Control, which wakes at once and moves the state
  * machine on. The display reads the time left straight from the timers.
  *
  * The timer service task must have a higher priority than Control
  * (configTIMER_TASK_PRIORITY), so callbacks are never delayed by tasks.
  *
  * Task trace (TRACE_TASKS): each task sets its trace variable to 1 while
  * it works and to 0 before it sleeps, as in the RTOS lab. traceLights
  * holds the light pattern and changes only when the lights change. Plot
  * them with the SWV Data Trace Timeline Graph to see execution times,
  * periods, preemption and the length of each light phase.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdint.h>
#include "timers.h"        /* FreeRTOS: xTimerGetExpiryTime(), xTimerIsTimerActive() */
#include "queue.h"         /* FreeRTOS: xQueueOverwrite() */
#include "hardware.h"
#include "delay_timer.h"
#include "crossing.h"
#include "display.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/** Longest time Control sleeps without a timer event: the input sampling
 *  period, in ms (two samples inside the 20 ms debounce time). */
#define CONTROL_PERIOD_MS     10U

/** Period of the Brightness task, in ms. */
#define BRIGHTNESS_PERIOD_MS  50U

/** Period of the Display task, in ms. */
#define DISPLAY_PERIOD_MS     100U

/** One event flag per delay timer: bit i belongs to timerTable[i]. */
#define TIMER_FLAGS_ALL       ((1UL << TMR_COUNT) - 1UL)

/** Comment out to remove the SWV task trace. */
#define TRACE_TASKS

#ifdef TRACE_TASKS
#define TRACE(var, value)     ((var) = (value))
#else
#define TRACE(var, value)     ((void)0)
#endif
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
/* SWV trace variables: global so the debugger finds them by name */
volatile uint8_t  traceControl;     /**< 1 while Control works. */
volatile uint8_t  traceBrightness;  /**< 1 while Brightness works. */
volatile uint8_t  traceDisplay;     /**< 1 while Display works. */
volatile uint32_t traceLights;      /**< Current light pattern (24 bits). */

static TimingConfig    cfg;                     /**< Read-only after start-up. */
static TrafficCrossing crossing;                /**< Owned by Control. */
static DelayTimer     *timerTable[TMR_COUNT];   /**< The logic's timers, TMR_ order. */
static osTimerId_t     osTimers[TMR_COUNT];     /**< The FreeRTOS timer behind each one. */

static osThreadId_t       controlTaskHandle;
static osThreadId_t       brightnessTaskHandle;
static osThreadId_t       displayTaskHandle;
static osMessageQueueId_t barQueueHandle;       /**< Control -> Display, 1 entry, overwritten. */

static const osThreadAttr_t controlTask_attributes = {
  .name       = "Control",
  .stack_size = 256 * 4,
  .priority   = (osPriority_t) osPriorityHigh,
};
static const osThreadAttr_t brightnessTask_attributes = {
  .name       = "Brightness",
  .stack_size = 128 * 4,
  .priority   = (osPriority_t) osPriorityBelowNormal,
};
static const osThreadAttr_t displayTask_attributes = {
  .name       = "Display",
  .stack_size = 256 * 4,
  .priority   = (osPriority_t) osPriorityLow,
};
/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
static void ControlTask(void *argument);
static void BrightnessTask(void *argument);
static void DisplayTask(void *argument);

static void     Timer_Callback(void *argument);
static void     Timers_Create(void);
static void     Timers_Dispatch(uint32_t flags);
static void     Timers_Apply(void);
static uint32_t Timers_Left(const DelayTimer *t, uint32_t now);
/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */
  Config_SetDefaults(&cfg);
  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  barQueueHandle = osMessageQueueNew(1U, sizeof(uint32_t) * DISPLAY_NUM_BARS, NULL);
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  controlTaskHandle    = osThreadNew(ControlTask,    NULL, &controlTask_attributes);
  brightnessTaskHandle = osThreadNew(BrightnessTask, NULL, &brightnessTask_attributes);
  displayTaskHandle    = osThreadNew(DisplayTask,    NULL, &displayTask_attributes);
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  /* Not used: the work is in the three tasks below. Ending it keeps it
     from waking every tick. (It can be removed in CubeMX.) */
  osThreadExit();
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/**
 * @brief  Control task: inputs, crossing logic and lights.
 *
 * Sleeps until a delay timer runs out or CONTROL_PERIOD_MS has passed,
 * whichever comes first. Then it marks the expired timers, samples the
 * inputs, runs the crossing logic, starts or stops the timers the logic
 * asked for and writes the lights. Owns the input pins, SPI3 and the
 * shift registers.
 *
 * @param  argument  Not used.
 */
static void ControlTask(void *argument)
{
  CrossingInputs in;
  uint32_t       remaining[DISPLAY_NUM_BARS];
  uint32_t       flags;
  uint32_t       now;
  uint32_t       lights;

  (void)argument;

  SR_Init();
  Crossing_Init(&crossing, &cfg, osKernelGetTickCount());
  Crossing_GetTimers(&crossing, timerTable);
  Timers_Create();
  Timers_Apply();                       /* starts the first green timer */
  SR_Write(Crossing_GetLights(&crossing));

  for (;;)
  {
    /* Wait for a timer event, or sample the inputs after CONTROL_PERIOD_MS */
    flags = osThreadFlagsWait(TIMER_FLAGS_ALL, osFlagsWaitAny, CONTROL_PERIOD_MS);
    TRACE(traceControl, 1U);
    if ((flags & osFlagsError) != 0U)
    {
      flags = 0U;                       /* timeout: no timer ran out */
    }
    Timers_Dispatch(flags);

    now = osKernelGetTickCount();       /* only used for debouncing */

    in.car[0] = Inputs_ReadCar(TL1_CAR);
    in.car[1] = Inputs_ReadCar(TL2_CAR);
    in.car[2] = Inputs_ReadCar(TL3_CAR);
    in.car[3] = Inputs_ReadCar(TL4_CAR);
    in.ped[0] = Inputs_ReadPed(PL1_SW);
    in.ped[1] = Inputs_ReadPed(PL2_SW);

    Crossing_Update(&crossing, &in, &cfg, now);
    Timers_Apply();
    lights = Crossing_GetLights(&crossing);
    SR_Write(lights);
    if (lights != traceLights)
    {
      TRACE(traceLights, lights);       /* one trace event per light change */
    }

    /* Newest remaining times for Display; an unread entry is replaced */
    Crossing_GetRemaining(&crossing, &cfg, Timers_Left, now, remaining);
    (void)xQueueOverwrite((QueueHandle_t)barQueueHandle, remaining);
    TRACE(traceControl, 0U);
  }
}

/**
 * @brief  Brightness task: potentiometer to LED brightness (R4.1).
 *
 * Owns ADC1 and the TIM3 compare value. Runs every BRIGHTNESS_PERIOD_MS.
 *
 * @param  argument  Not used.
 */
static void BrightnessTask(void *argument)
{
  uint32_t next;

  (void)argument;

  Pot_Init();
  next = osKernelGetTickCount();

  for (;;)
  {
    TRACE(traceBrightness, 1U);
    LED_SetBrightness(Brightness_FromAdc(Pot_Read()));
    TRACE(traceBrightness, 0U);

    next += BRIGHTNESS_PERIOD_MS;
    (void)osDelayUntil(next);
  }
}

/**
 * @brief  Display task: remaining waiting times on the OLED (R4.2).
 *
 * Owns SPI2 and the OLED. Runs every DISPLAY_PERIOD_MS and draws the
 * newest times from Control; keeps the previous ones if none arrived.
 *
 * @param  argument  Not used.
 */
static void DisplayTask(void *argument)
{
  uint32_t remaining[DISPLAY_NUM_BARS] = {0};
  uint32_t total[DISPLAY_NUM_BARS];
  uint32_t next;

  (void)argument;

  Display_Init();
  Crossing_GetBarTotals(&cfg, total);
  next = osKernelGetTickCount();

  for (;;)
  {
    TRACE(traceDisplay, 1U);
    (void)osMessageQueueGet(barQueueHandle, remaining, NULL, 0U);
    Display_DrawBars(remaining, total);
    TRACE(traceDisplay, 0U);

    next += DISPLAY_PERIOD_MS;
    (void)osDelayUntil(next);
  }
}

/**
 * @brief  Runs in the timer service task when a delay timer runs out.
 *
 * Only sets that timer's event flag on Control; Control does the work.
 *
 * @param  argument  The timer's event flag (1 << its table position).
 */
static void Timer_Callback(void *argument)
{
  (void)osThreadFlagsSet(controlTaskHandle, (uint32_t)(uintptr_t)argument);
}

/**
 * @brief  Create one FreeRTOS timer for each of the crossing's delay timers.
 *
 * The blink timers are periodic, all others one-shot.
 */
static void Timers_Create(void)
{
  for (uint8_t i = 0U; i < TMR_COUNT; i++)
  {
    timerTable[i]->id = i;
    osTimers[i] = osTimerNew(Timer_Callback,
                             timerTable[i]->periodic ? osTimerPeriodic : osTimerOnce,
                             (void *)(uintptr_t)(1UL << i),
                             NULL);
    if (osTimers[i] == NULL)
    {
      Error_Handler();
    }
  }
}

/**
 * @brief  Mark the delay timers whose event flags arrived as expired.
 *
 * @param  flags  Event flags returned by osThreadFlagsWait().
 */
static void Timers_Dispatch(uint32_t flags)
{
  for (uint8_t i = 0U; i < TMR_COUNT; i++)
  {
    if ((flags & (1UL << i)) != 0U)
    {
      DelayTimer_Expire(timerTable[i]);
    }
  }
}

/**
 * @brief  Carry out the start and stop requests the logic made.
 *
 * After starting or stopping a timer its event flag is cleared. A flag
 * from the old run could otherwise still be waiting and end the new run
 * early. This is safe because the timer service task has a higher
 * priority than Control: by the time osTimerStart() returns, any
 * callback of the old run has already happened. Durations are in ms,
 * which equal ticks at configTICK_RATE_HZ = 1000.
 */
static void Timers_Apply(void)
{
  for (uint8_t i = 0U; i < TMR_COUNT; i++)
  {
    DelayTimer *t = timerTable[i];

    if (t->stopReq)
    {
      (void)osTimerStop(osTimers[i]);   /* error if not running: harmless */
      (void)osThreadFlagsClear(1UL << i);
      t->stopReq = false;
      t->running = false;
    }

    if (t->startReq)
    {
      (void)osTimerStart(osTimers[i], t->duration);
      (void)osThreadFlagsClear(1UL << i);
      t->startReq = false;
      t->running  = true;
    }
  }
}

/**
 * @brief  Time left on a delay timer, read from its FreeRTOS timer.
 *
 * @param  t    Delay timer.
 * @param  now  Not used: the RTOS tick count is read directly.
 * @return Ticks (ms) until the timer runs out, or 0 if it is not running.
 */
static uint32_t Timers_Left(const DelayTimer *t, uint32_t now)
{
  TimerHandle_t timer = (TimerHandle_t)osTimers[t->id];

  (void)now;

  if (xTimerIsTimerActive(timer) == pdFALSE)
  {
    return 0U;
  }
  return (uint32_t)(xTimerGetExpiryTime(timer) - xTaskGetTickCount());
}

/* USER CODE END Application */

