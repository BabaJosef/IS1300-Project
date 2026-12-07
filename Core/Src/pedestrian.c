/**
 * @file    pedestrian.c
 * @brief   Implementation of Task 1: Pedestrian crossing.
 * @author  Bryan, Josef
 */

/* Includes ------------------------------------------------------------------*/

#include <stddef.h>
#include "pedestrian.h"

/* Private defines -----------------------------------------------------------*/
#define PED_CAR_RED     (TL1_RED    | TL3_RED)
#define PED_CAR_YELLOW  (TL1_YELLOW | TL3_YELLOW)
#define PED_CAR_GREEN   (TL1_GREEN  | TL3_GREEN)

#define PED_LIGHT_RED    PL1_RED
#define PED_LIGHT_GREEN  PL1_GREEN
#define PED_LIGHT_BLUE   PL1_BLUE


/* Private variables ---------------------------------------------------------*/


/* Public functions ----------------------------------------------------------*/
/**
 * @brief Initialize the pedestrian crossing state machine.
 *
 * Sets the initial state to PED_IDLE, resets all timing variables,
 * clears pending requests and initializes the debounce filter.
 *
 * @param[out] ped  Pedestrian crossing structure.
 * @param      now  Current tick value in ms.
 */
void Pedestrian_Init(PedestrianCrossing *ped, uint32_t now)
{
    if (ped == NULL)
    {
        return;
    }

    ped->state          = PED_IDLE;
    ped->stateStart     = now;
    ped->requestStart   = now;
    ped->lastToggle     = now;
    ped->requestPending = false;
    ped->indicatorOn    = false;

    Debounce_Init(&ped->button, false, now);
}

/**
 * @brief Handle pedestrian button input.
 *
 * Updates the debounce filter and registers a new pedestrian
 * request if the crossing is currently idle.
 *
 * @param[in,out] ped  Pedestrian crossing structure.
 * @param         raw  Raw button reading.
 * @param         now  Current tick value in ms.
 */
void Pedestrian_HandleInput(PedestrianCrossing *ped,
                            bool raw, uint32_t now)
{
    if (ped == NULL)
    {
        return;
    }

    /* Update the debounce filter */
    Debounce_Update(&ped->button, raw, now);

    /* Register a new pedestrian request */
    if (Debounce_Pressed(&ped->button) &&
        ped->state == PED_IDLE &&
        !ped->requestPending)
    {
        ped->requestPending = true;
        ped->requestStart   = now;
    }
}

/**
 * @brief Update the pedestrian request indicator.
 *
 * Toggles the indicator every toggleFreq ms while the
 * pedestrian is waiting to cross.
 *
 * @param[in,out] ped  Pedestrian crossing structure.
 * @param[in]     cfg  Timing configuration.
 * @param         now  Current tick value in ms.
 */
void Pedestrian_UpdateIndicator(PedestrianCrossing *ped,
                                const TimingConfig *cfg,
                                uint32_t now)
{
    if (ped == NULL || cfg == NULL)
    {
        return;
    }

    if (ped->state == PED_WAITING ||
        ped->state == PED_CAR_STOPPING)
    {
        if (Timer_Elapsed(ped->lastToggle, now, cfg->toggleFreq))
        {
            ped->indicatorOn = !ped->indicatorOn;
            ped->lastToggle = now;
        }
    }
    else
    {
        ped->indicatorOn = false;
    }
}

/**
 * @brief Update the pedestrian crossing state machine.
 *
 * Handles state transitions based on pedestrian requests
 * and the configured timing values.
 *
 * @param[in,out] ped  Pedestrian crossing structure.
 * @param[in]     cfg  Timing configuration.
 * @param         now  Current tick value in ms.
 */
void Pedestrian_UpdateState(PedestrianCrossing *ped,
                            const TimingConfig *cfg,
                            uint32_t now)
{
    if (ped == NULL || cfg == NULL)
    {
        return;
    }

    /* Prevent unsigned subtraction from underflowing */
    if (cfg->pedestrianDelay < cfg->orangeDelay)
    {
        return;
    }

    switch (ped->state)
    {
        case PED_IDLE:

            if (ped->requestPending)
            {
                ped->state       = PED_WAITING;
                ped->stateStart  = now;
                ped->lastToggle  = now;
                ped->indicatorOn = true;
            }

            break;

        case PED_WAITING:

            if (Timer_Elapsed(ped->requestStart,
                              now,
                              cfg->pedestrianDelay -
                              cfg->orangeDelay))
            {
                ped->state      = PED_CAR_STOPPING;
                ped->stateStart = now;
            }

            break;

        case PED_CAR_STOPPING:

            if (Timer_Elapsed(ped->stateStart,
                              now,
                              cfg->orangeDelay))
            {
                ped->state       = PED_WALKING;
                ped->stateStart  = now;
                ped->indicatorOn = false;
            }

            break;

        case PED_WALKING:

            if (Timer_Elapsed(ped->stateStart,
                              now,
                              cfg->walkingDelay))
            {
                ped->state      = PED_CAR_STARTING;
                ped->stateStart = now;
            }

            break;

        case PED_CAR_STARTING:

            if (Timer_Elapsed(ped->stateStart,
                              now,
                              cfg->orangeDelay))
            {
                ped->state          = PED_IDLE;
                ped->stateStart     = now;
                ped->requestPending = false;
                ped->indicatorOn    = false;
            }

            break;

        default:

            Pedestrian_Init(ped, now);
            break;
    }
}

/**
 * @brief Generate the LED pattern for the current pedestrian state.
 *
 * @param[in] ped  Pedestrian crossing structure.
 * @return The LED bit pattern for the shift registers.
 */
uint32_t Pedestrian_GetLights(const PedestrianCrossing *ped)
{
    uint32_t lights = 0U;

    if (ped == NULL)
    {
        return PED_CAR_RED | PED_LIGHT_RED;
    }

    switch (ped->state)
    {
        case PED_IDLE:
        case PED_WAITING:

            lights = PED_CAR_GREEN | PED_LIGHT_RED;
            break;

        case PED_CAR_STOPPING:
        case PED_CAR_STARTING:

            lights = PED_CAR_YELLOW | PED_LIGHT_RED;
            break;

        case PED_WALKING:

            lights = PED_CAR_RED | PED_LIGHT_GREEN;
            break;

        default:

            lights = PED_CAR_RED | PED_LIGHT_RED;
            break;
    }

    /* Add the blue indicator during the waiting phases */
    if (ped->indicatorOn &&
        (ped->state == PED_WAITING ||
         ped->state == PED_CAR_STOPPING))
    {
        lights |= PED_LIGHT_BLUE;
    }

    return lights;
}

/* Private functions ---------------------------------------------------------*/
