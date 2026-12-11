/**
 * @file    traffic_crossing.c
 * @brief   Main loops for Task 1 (pedestrian crossing), Task 2 (car
 *          crossing) and Task 3+4 (complete crossing with display and
 *          brightness control), selected with TASK_NUMBER.
 *
 * These are the superloop versions, used without FreeRTOS. The delay
 * timers of the state machines run on the software clock
 * (SoftTimer_Poll before each update, SoftTimer_Apply after it).
 * The FreeRTOS version of Task 3+4 is in freertos.c.
 * @author  Bryan, Josef
 * @date    2026-12-08
 */

/* Includes ------------------------------------------------------------------*/

#include "traffic_crossing.h"
#include "pedestrian.h"
#include "cars.h"
#include "crossing.h"
#include "display.h"
#include "hardware.h"
#include "delay_timer.h"
#include "main.h"

/* Private defines -----------------------------------------------------------*/
/** Task to run: 1 = pedestrian crossing, 2 = car crossing,
 *  3 = complete crossing with display and brightness (Task 3 + 4). */
#define TASK_NUMBER 3

/** How often the potentiometer is read, in ms. */
#define POT_PERIOD_MS      50U

/** How often the OLED display is redrawn, in ms. */
#define DISPLAY_PERIOD_MS  100U

/* Private function prototypes -----------------------------------------------*/

static void Task1_Program(void);
static void Task2_Program(void);
static void Task3_Program(void);

/* Public functions ----------------------------------------------------------*/

/**
 * @brief  Run the implementation task selected by TASK_NUMBER.
 *
 * Does not return: each task runs its own endless loop.
 * An unknown TASK_NUMBER stops in Error_Handler().
 */
void traffic_crossing_program(void)
{
    switch (TASK_NUMBER) {
    case 1:
        Task1_Program();
        break;
    case 2:
        Task2_Program();
        break;
    case 3:
        Task3_Program();
        break;
    default:
        Error_Handler();
        break;
    }
}

/* Private functions ---------------------------------------------------------*/

/**
 * @brief  Task 1: pedestrian crossing PL1 with the vertical car lights.
 *
 * Reads the PL1 button, runs the pedestrian state machine and writes
 * the lights to the shift registers every millisecond. Never returns.
 */
static void Task1_Program(void)
{
    TimingConfig cfg;
    PedestrianCrossing ped;
    DelayTimer *timers[2];

    uint32_t now;
    uint32_t lights;

    /* Initialize hardware */
    SR_Init();

    /* Initialize timing configuration */
    Config_SetDefaults(&cfg);

    /* Initialize pedestrian crossing */
    Pedestrian_Init(&ped, PL1_SW, HAL_GetTick());
    Pedestrian_GetTimers(&ped, timers);

    /* Set initial traffic lights */
    SR_Write(Pedestrian_GetLights(&ped));

    while (1)
    {
        now = HAL_GetTick();

        /* Mark the delay timers that ran out */
        SoftTimer_Poll(timers, 2U, now);

        /* Read and process pedestrian button */
        Pedestrian_HandleInput(&ped,
                               Inputs_ReadPed(PL1_SW),
                               now);

        /* Update state machine */
        Pedestrian_UpdateState(&ped, &cfg, now, true);

        /* Update blue indicator */
        Pedestrian_UpdateIndicator(&ped);

        /* Start and stop the timers the state machine asked for */
        SoftTimer_Apply(timers, 2U, now);

        /* Generate LED pattern */
        lights = Pedestrian_GetLights(&ped);

        /* Update physical traffic lights */
        SR_Write(lights);

        HAL_Delay(1);
    }
}

/**
 * @brief  Task 2: car crossing with all four car lights.
 *
 * Reads the four car switches, runs the car crossing state machine and
 * writes the lights to the shift registers every millisecond. Never returns.
 */
static void Task2_Program(void)
{
    TimingConfig cfg;
    CarCrossing car;
    DelayTimer *timers[2];

    uint32_t now;
    uint32_t lights;

    /* Initialize hardware */
    SR_Init();

    /* Initialize timing configuration */
    Config_SetDefaults(&cfg);

    /* Initialize car crossing */
    CarCrossing_Init(&car, &cfg, HAL_GetTick());
    CarCrossing_GetTimers(&car, timers);

    /* Set initial traffic lights */
    SR_Write(CarCrossing_GetLights(&car));

    while (1)
    {
        now = HAL_GetTick();

        /* Mark the delay timers that ran out */
        SoftTimer_Poll(timers, 2U, now);

        /* Read and process all four car switches */
        CarCrossing_HandleInputs(&car,
                                 Inputs_ReadCar(TL1_CAR),
                                 Inputs_ReadCar(TL2_CAR),
                                 Inputs_ReadCar(TL3_CAR),
                                 Inputs_ReadCar(TL4_CAR),
                                 now);

        /* Update state machine */
        CarCrossing_UpdateState(&car, &cfg, now);

        /* Start and stop the timers the state machine asked for */
        SoftTimer_Apply(timers, 2U, now);

        /* Generate LED pattern */
        lights = CarCrossing_GetLights(&car);

        /* Update physical traffic lights */
        SR_Write(lights);

        HAL_Delay(1);
    }
}

/**
 * @brief  Task 3 + 4: complete crossing with display and brightness.
 *
 * Runs the car crossing and both pedestrian crossings together (Task 3),
 * shows the remaining waiting times on the OLED and sets the LED
 * brightness from the potentiometer (Task 4). Never returns.
 */
static void Task3_Program(void)
{
    TimingConfig    cfg;
    TrafficCrossing crossing;
    CrossingInputs  in;
    DelayTimer     *timers[TMR_COUNT];
    uint32_t        remaining[DISPLAY_NUM_BARS];
    uint32_t        total[DISPLAY_NUM_BARS];
    uint32_t        now;
    uint32_t        lastPot;
    uint32_t        lastDisplay;

    /* Initialize hardware */
    SR_Init();
    Pot_Init();
    Display_Init();

    /* Initialize timing and the crossing */
    Config_SetDefaults(&cfg);
    Crossing_Init(&crossing, &cfg, HAL_GetTick());
    Crossing_GetTimers(&crossing, timers);

    /* Full length of each display bar: P1 W1 P2 W2 G1 R1 G2 R2 */
    Crossing_GetBarTotals(&cfg, total);

    lastPot     = HAL_GetTick();
    lastDisplay = HAL_GetTick();

    while (1)
    {
        now = HAL_GetTick();

        /* Mark the delay timers that ran out */
        SoftTimer_Poll(timers, TMR_COUNT, now);

        /* Read all inputs */
        in.car[0] = Inputs_ReadCar(TL1_CAR);
        in.car[1] = Inputs_ReadCar(TL2_CAR);
        in.car[2] = Inputs_ReadCar(TL3_CAR);
        in.car[3] = Inputs_ReadCar(TL4_CAR);
        in.ped[0] = Inputs_ReadPed(PL1_SW);
        in.ped[1] = Inputs_ReadPed(PL2_SW);

        /* Update the crossing and the lights */
        Crossing_Update(&crossing, &in, &cfg, now);
        SoftTimer_Apply(timers, TMR_COUNT, now);
        SR_Write(Crossing_GetLights(&crossing));

        /* Brightness from the potentiometer (R4.1) */
        if (Timer_Elapsed(lastPot, now, POT_PERIOD_MS))
        {
            LED_SetBrightness(Brightness_FromAdc(Pot_Read()));
            lastPot = now;
        }

        /* Remaining waiting times on the display (R4.2) */
        if (Timer_Elapsed(lastDisplay, now, DISPLAY_PERIOD_MS))
        {
            Crossing_GetRemaining(&crossing, &cfg, SoftTimer_Left, now, remaining);
            Display_DrawBars(remaining, total);
            lastDisplay = now;
        }

        HAL_Delay(1);
    }
}
