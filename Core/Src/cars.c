/**
 * @file    cars.c
 * @brief   Implementation of Task 2: Car crossing.
 * @author  Bryan, Josef
 */

/* Includes ------------------------------------------------------------------*/

#include <stddef.h>
#include "cars.h"

/* Private defines -----------------------------------------------------------*/

#define VERTICAL_RED       (TL1_RED    | TL3_RED)
#define VERTICAL_YELLOW    (TL1_YELLOW | TL3_YELLOW)
#define VERTICAL_GREEN     (TL1_GREEN  | TL3_GREEN)

#define HORIZONTAL_RED     (TL2_RED    | TL4_RED)
#define HORIZONTAL_YELLOW  (TL2_YELLOW | TL4_YELLOW)
#define HORIZONTAL_GREEN   (TL2_GREEN  | TL4_GREEN)

/* Private variables ---------------------------------------------------------*/

/* Private function prototypes -----------------------------------------------*/

static bool CarCrossing_ShouldSwitch(CarCrossing *car,
                                    const TimingConfig *cfg,
                                    bool greenActive,
                                    bool redActive,
                                    uint32_t now);


/* Public functions ----------------------------------------------------------*/



/**
 * @brief Initialize the car crossing state machine.
 *
 * The vertical direction starts green and the
 * horizontal direction starts red.
 *
 * @param[out] car  Car crossing structure.
 * @param      now  Current tick value in ms.
 */
void CarCrossing_Init(CarCrossing *car, uint32_t now)
{
    if (car == NULL)
    {
        return;
    }

    car->state            = CAR_VERTICAL_GREEN;
    car->stateStart       = now;
    car->waitingStart     = now;

    car->waitingActive    = false;
    car->verticalActive   = false;
    car->horizontalActive = false;

    /* Initialize all four debounce filters */
    for (uint8_t i = 0; i < 4; i++)
    {
        Debounce_Init(&car->cars[i], false, now);
    }
}

/**
 * @brief Process and debounce the four car switches.
 *
 * @param[in,out] car  Car crossing structure.
 * @param         tl1  Raw reading from car switch 1.
 * @param         tl2  Raw reading from car switch 2.
 * @param         tl3  Raw reading from car switch 3.
 * @param         tl4  Raw reading from car switch 4.
 * @param         now  Current tick value in ms.
 */
void CarCrossing_HandleInputs(CarCrossing *car,
                              bool tl1, bool tl2,
                              bool tl3, bool tl4,
                              uint32_t now)
{
    if (car == NULL)
    {
        return;
    }

    /* Update individual debounce filters */
    bool car1 = Debounce_Update(&car->cars[0], tl1, now);
    bool car2 = Debounce_Update(&car->cars[1], tl2, now);
    bool car3 = Debounce_Update(&car->cars[2], tl3, now);
    bool car4 = Debounce_Update(&car->cars[3], tl4, now);

    /* Determine whether either direction contains cars */
    car->verticalActive   = car1 || car3;
    car->horizontalActive = car2 || car4;
}


/**
 * @brief Update the car crossing state machine.
 *
 * @param[in,out] car  Car crossing structure.
 * @param[in]     cfg  Timing configuration.
 * @param         now  Current tick value in ms.
 */
void CarCrossing_UpdateState(CarCrossing *car,
                             const TimingConfig *cfg,
                             uint32_t now)
{
    if (car == NULL || cfg == NULL)
    {
        return;
    }

    switch (car->state)
    {
        case CAR_VERTICAL_GREEN:

            if (CarCrossing_ShouldSwitch(car, cfg,
                                         car->verticalActive,
                                         car->horizontalActive,
                                         now))
            {
                car->state         = CAR_VERTICAL_STOPPING;
                car->stateStart    = now;
                car->waitingActive = false;
            }

            break;

        case CAR_VERTICAL_STOPPING:

            if (Timer_Elapsed(car->stateStart,
                              now,
                              cfg->orangeDelay))
            {
                car->state      = CAR_HORIZONTAL_STARTING;
                car->stateStart = now;
            }

            break;

        case CAR_HORIZONTAL_STARTING:

            if (Timer_Elapsed(car->stateStart,
                              now,
                              cfg->orangeDelay))
            {
                car->state      = CAR_HORIZONTAL_GREEN;
                car->stateStart = now;
            }

            break;

        case CAR_HORIZONTAL_GREEN:

            if (CarCrossing_ShouldSwitch(car, cfg,
                                         car->horizontalActive,
                                         car->verticalActive,
                                         now))
            {
                car->state         = CAR_HORIZONTAL_STOPPING;
                car->stateStart    = now;
                car->waitingActive = false;
            }

            break;

        case CAR_HORIZONTAL_STOPPING:

            if (Timer_Elapsed(car->stateStart,
                              now,
                              cfg->orangeDelay))
            {
                car->state      = CAR_VERTICAL_STARTING;
                car->stateStart = now;
            }

            break;

        case CAR_VERTICAL_STARTING:

            if (Timer_Elapsed(car->stateStart,
                              now,
                              cfg->orangeDelay))
            {
                car->state      = CAR_VERTICAL_GREEN;
                car->stateStart = now;
            }

            break;

        default:

            CarCrossing_Init(car, now);
            break;
    }
}

/**
 * @brief Generate the LED pattern for the car crossing.
 *
 * @param[in] car  Car crossing structure.
 * @return LED bit pattern for the shift registers.
 */
uint32_t CarCrossing_GetLights(const CarCrossing *car)
{
    if (car == NULL)
    {
        return VERTICAL_RED | HORIZONTAL_RED;
    }

    switch (car->state)
    {
        case CAR_VERTICAL_GREEN:

            return VERTICAL_GREEN | HORIZONTAL_RED;

        case CAR_VERTICAL_STOPPING:

            return VERTICAL_YELLOW | HORIZONTAL_RED;

        case CAR_HORIZONTAL_STARTING:

            return VERTICAL_RED | HORIZONTAL_YELLOW;

        case CAR_HORIZONTAL_GREEN:

            return VERTICAL_RED | HORIZONTAL_GREEN;

        case CAR_HORIZONTAL_STOPPING:

            return VERTICAL_RED | HORIZONTAL_YELLOW;

        case CAR_VERTICAL_STARTING:

            return VERTICAL_YELLOW | HORIZONTAL_RED;

        default:

            return VERTICAL_RED | HORIZONTAL_RED;
    }
}

/* Private functions ---------------------------------------------------------*/

/**
 * @brief Determine whether the traffic direction should change.
 *
 * @param[in,out] car          Car crossing structure.
 * @param[in]     cfg          Timing configuration.
 * @param         greenActive  Cars present in the green direction.
 * @param         redActive    Cars present in the red direction.
 * @param         now          Current tick value in ms.
 *
 * @return True if the traffic direction should change.
 */
static bool CarCrossing_ShouldSwitch(CarCrossing *car,
                                    const TimingConfig *cfg,
                                    bool greenActive,
                                    bool redActive,
                                    uint32_t now)
{
    /* No cars waiting at red */
    if (!redActive)
    {
        car->waitingActive = false;

        /* No cars in either direction */
        if (!greenActive)
        {
            return Timer_Elapsed(car->stateStart,
                                 now,
                                 cfg->greenDelay);
        }

        /* Cars driving and nobody waiting */
        return false;
    }

    /* Cars waiting, but nobody driving */
    if (!greenActive)
    {
        car->waitingActive = false;

        return true;
    }

    /* Cars present in both directions */
    if (!car->waitingActive)
    {
        car->waitingActive = true;
        car->waitingStart  = now;
    }

    /* Account for both orange transitions */
    uint32_t switchDelay = 0U;

    if (cfg->orangeDelay <= cfg->redDelayMax / 2U)
    {
        switchDelay = cfg->redDelayMax -
                      2U * cfg->orangeDelay;
    }

    return Timer_Elapsed(car->waitingStart,
                         now,
                         switchDelay);
}
