/* Includes ------------------------------------------------------------------*/

#include "traffic_crossing.h"
#include "pedestrian.h"
#include "cars.h"
#include "hardware.h"
#include "main.h"

/* Private defines -----------------------------------------------------------*/
#define TASK_NUMBER 2

/* Private function prototypes -----------------------------------------------*/

static void Task1_Program(void);
static void Task2_Program(void);

/* Public functions ----------------------------------------------------------*/

void traffic_crossing_program(void)
{


    switch(TASK_NUMBER){

		case 1:
			Task1_Program();
		case 2:
			Task2_Program();
		default:
			Error_Handler();
			break;
		}

}



static void Task1_Program(void)
{
    TimingConfig cfg;
    PedestrianCrossing ped;

    uint32_t now;
    uint32_t lights;

    /* Initialize hardware */
    SR_Init();

    /* Initialize timing configuration */
    Config_SetDefaults(&cfg);

    /* Initialize pedestrian crossing */
    Pedestrian_Init(&ped, HAL_GetTick());

    /* Set initial traffic lights */
    SR_Write(Pedestrian_GetLights(&ped));

    while (1)
    {
        now = HAL_GetTick();

        /* Read and process pedestrian button */
        Pedestrian_HandleInput(&ped,
                               Inputs_ReadPed(PL1_SW),
                               now);

        /* Update state machine */
        Pedestrian_UpdateState(&ped, &cfg, now);

        /* Update blue indicator */
        Pedestrian_UpdateIndicator(&ped, &cfg, now);

        /* Generate LED pattern */
        lights = Pedestrian_GetLights(&ped);

        /* Update physical traffic lights */
        SR_Write(lights);

        HAL_Delay(1);
    }
}


static void Task2_Program(void)
{
    TimingConfig cfg;
    CarCrossing car;

    uint32_t now;
    uint32_t lights;

    /* Initialize hardware */
    SR_Init();

    /* Initialize timing configuration */
    Config_SetDefaults(&cfg);

    /* Initialize car crossing */
    CarCrossing_Init(&car, HAL_GetTick());

    /* Set initial traffic lights */
    SR_Write(CarCrossing_GetLights(&car));

    while (1)
    {
        now = HAL_GetTick();

        /* Read and process all four car switches */
        CarCrossing_HandleInputs(&car,
                                 Inputs_ReadCar(TL1_CAR),
                                 Inputs_ReadCar(TL2_CAR),
                                 Inputs_ReadCar(TL3_CAR),
                                 Inputs_ReadCar(TL4_CAR),
                                 now);

        /* Update state machine */
        CarCrossing_UpdateState(&car, &cfg, now);

        /* Generate LED pattern */
        lights = CarCrossing_GetLights(&car);

        /* Update physical traffic lights */
        SR_Write(lights);

        HAL_Delay(1);
    }
}

