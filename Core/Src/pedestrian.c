/**
 * @file    pedestrian.c
 * @brief   Implementation of Task 1: Pedestrian crossing.
 *
 * Each state starts its DelayTimer when it is entered and the state
 * machine moves on when the timer has expired. The blue indicator is
 * toggled by a periodic DelayTimer.
 * @author  Bryan, Josef
 * @date    2026-12-08
 */

/* Includes ------------------------------------------------------------------*/

#include <stddef.h>
#include "pedestrian.h"

/* Private variables ---------------------------------------------------------*/

/** @name Light masks per crossing: [0] = PL1 across the vertical road
 *        (TL1, TL3), [1] = PL2 across the horizontal road (TL2, TL4).
 *  @{
 */
static const uint32_t carRed[2]    = { TL1_RED    | TL3_RED,    TL2_RED    | TL4_RED    };  /**< Red car lights of the crossed road. */
static const uint32_t carYellow[2] = { TL1_YELLOW | TL3_YELLOW, TL2_YELLOW | TL4_YELLOW };  /**< Yellow car lights of the crossed road. */
static const uint32_t carGreen[2]  = { TL1_GREEN  | TL3_GREEN,  TL2_GREEN  | TL4_GREEN  };  /**< Green car lights of the crossed road. */
static const uint32_t walkRed[2]   = { PL1_RED,   PL2_RED   };  /**< Red pedestrian light. */
static const uint32_t walkGreen[2] = { PL1_GREEN, PL2_GREEN };  /**< Green pedestrian light. */
static const uint32_t walkBlue[2]  = { PL1_BLUE,  PL2_BLUE  };  /**< Blue indicator light. */
/** @} */

/* Private function prototypes -----------------------------------------------*/

static uint8_t Pedestrian_Index(const PedestrianCrossing *ped);


/* Public functions ----------------------------------------------------------*/
/**
 * @brief Initialize the pedestrian crossing state machine.
 *
 * Sets the initial state to PED_IDLE, stops both timers,
 * clears pending requests and initializes the debounce filter.
 *
 * @param[out] ped       Pedestrian crossing structure.
 * @param      crossing  PL1_SW or PL2_SW: which crossing this is.
 * @param      now       Current tick value in ms.
 */
void Pedestrian_Init(PedestrianCrossing *ped, uint8_t crossing, uint32_t now)
{
    if (ped == NULL)
    {
        return;
    }

    ped->state          = PED_IDLE;
    ped->crossing       = crossing;
    ped->requestPending = false;
    ped->indicatorOn    = false;

    DelayTimer_Init(&ped->stateTimer, false);
    DelayTimer_Init(&ped->blinkTimer, true);
    DelayTimer_Stop(&ped->stateTimer);   /* in case they were running before a re-init */
    DelayTimer_Stop(&ped->blinkTimer);

    Debounce_Init(&ped->button, false, now);
}

/**
 * @brief List the crossing's delay timers, for the clock owner.
 *
 * @param[in]  ped     Pedestrian crossing structure.
 * @param[out] timers  [0] = state timer, [1] = blink timer.
 */
void Pedestrian_GetTimers(PedestrianCrossing *ped, DelayTimer *timers[2])
{
    timers[0] = &ped->stateTimer;
    timers[1] = &ped->blinkTimer;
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
    }
}

/**
 * @brief Update the pedestrian request indicator.
 *
 * Toggles the indicator each time the blink timer (period toggleFreq)
 * runs out while the pedestrian is waiting to cross.
 *
 * @param[in,out] ped  Pedestrian crossing structure.
 */
void Pedestrian_UpdateIndicator(PedestrianCrossing *ped)
{
    if (ped == NULL)
    {
        return;
    }

    if (ped->state == PED_WAITING ||
        ped->state == PED_CAR_STOPPING)
    {
        if (DelayTimer_TakeExpired(&ped->blinkTimer))
        {
            ped->indicatorOn = !ped->indicatorOn;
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
 * and the configured timing values. The walk phase only starts
 * once @p carsStopped is true.
 *
 * @param[in,out] ped          Pedestrian crossing structure.
 * @param[in]     cfg          Timing configuration.
 * @param         now          Current tick value in ms.
 * @param         carsStopped  The cars crossing this crosswalk are held red.
 *                             Always true in Task 1.
 */
void Pedestrian_UpdateState(PedestrianCrossing *ped,
                            const TimingConfig *cfg,
                            uint32_t now,
                            bool carsStopped)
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
                /* Cars start stopping orangeDelay before pedestrianDelay
                   is up, so they are red exactly pedestrianDelay after
                   the press (R1.3) */
                ped->state       = PED_WAITING;
                ped->indicatorOn = true;
                DelayTimer_Start(&ped->stateTimer,
                                 cfg->pedestrianDelay - cfg->orangeDelay);
                DelayTimer_Start(&ped->blinkTimer, cfg->toggleFreq);
            }

            break;

        case PED_WAITING:

            if (DelayTimer_Expired(&ped->stateTimer))
            {
                ped->state = PED_CAR_STOPPING;
                DelayTimer_Start(&ped->stateTimer, cfg->orangeDelay);
            }

            break;

        case PED_CAR_STOPPING:

            if (DelayTimer_Expired(&ped->stateTimer) &&
                carsStopped)
            {
                ped->state       = PED_WALKING;
                ped->indicatorOn = false;
                DelayTimer_Stop(&ped->blinkTimer);
                DelayTimer_Start(&ped->stateTimer, cfg->walkingDelay);
            }

            break;

        case PED_WALKING:

            if (DelayTimer_Expired(&ped->stateTimer))
            {
                ped->state = PED_CAR_STARTING;
                DelayTimer_Start(&ped->stateTimer, cfg->orangeDelay);
            }

            break;

        case PED_CAR_STARTING:

            if (DelayTimer_Expired(&ped->stateTimer))
            {
                ped->state          = PED_IDLE;
                ped->requestPending = false;
                ped->indicatorOn    = false;
            }

            break;

        default:

            Pedestrian_Init(ped, ped->crossing, now);
            break;
    }
}

/**
 * @brief Generate the LED pattern for the current pedestrian state.
 *
 * Includes the car lights of the lanes crossing this crosswalk (Task 1).
 *
 * @param[in] ped  Pedestrian crossing structure.
 * @return The LED bit pattern for the shift registers.
 */
uint32_t Pedestrian_GetLights(const PedestrianCrossing *ped)
{
    uint32_t cars;
    uint8_t  i;

    if (ped == NULL)
    {
        return carRed[0] | walkRed[0];
    }

    i = Pedestrian_Index(ped);

    switch (ped->state)
    {
        case PED_IDLE:
        case PED_WAITING:

            cars = carGreen[i];
            break;

        case PED_CAR_STOPPING:
        case PED_CAR_STARTING:

            cars = carYellow[i];
            break;

        default:   /* PED_WALKING */

            cars = carRed[i];
            break;
    }

    return cars | Pedestrian_GetWalkLights(ped);
}

/**
 * @brief Generate only the pedestrian lights of this crossing.
 *
 * Red, or green during the walk phase, plus the blue indicator
 * while it is on. Used in Task 3, where the car lights come from
 * the car crossing.
 *
 * @param[in] ped  Pedestrian crossing structure.
 * @return The LED bit pattern for this crossing's pedestrian lights.
 */
uint32_t Pedestrian_GetWalkLights(const PedestrianCrossing *ped)
{
    uint32_t lights;
    uint8_t  i;

    if (ped == NULL)
    {
        return walkRed[0];
    }

    i = Pedestrian_Index(ped);
    lights = (ped->state == PED_WALKING) ? walkGreen[i] : walkRed[i];

    /* Add the blue indicator during the waiting phases */
    if (ped->indicatorOn &&
        (ped->state == PED_WAITING ||
         ped->state == PED_CAR_STOPPING))
    {
        lights |= walkBlue[i];
    }

    return lights;
}

/**
 * @brief Check whether a request is being served.
 *
 * @param[in] ped  Pedestrian crossing structure.
 * @return True from the accepted press until the walk phase ends.
 */
bool Pedestrian_IsActive(const PedestrianCrossing *ped)
{
    return (ped->state == PED_WAITING) ||
           (ped->state == PED_CAR_STOPPING) ||
           (ped->state == PED_WALKING);
}

/**
 * @brief Check whether the pedestrian light is green.
 *
 * @param[in] ped  Pedestrian crossing structure.
 * @return True during the walk phase.
 */
bool Pedestrian_IsWalking(const PedestrianCrossing *ped)
{
    return ped->state == PED_WALKING;
}

/**
 * @brief Check whether the crossing cars must start stopping now.
 *
 * True once the waiting timer (pedestrianDelay - orangeDelay) has run
 * out, so the cars can be red pedestrianDelay ms after the press (R1.3),
 * and until the walk phase ends.
 *
 * @param[in] ped  Pedestrian crossing structure.
 * @return True if the crossing road must be stopped.
 */
bool Pedestrian_NeedsStop(const PedestrianCrossing *ped)
{
    switch (ped->state)
    {
        case PED_WAITING:
            return DelayTimer_Expired(&ped->stateTimer);

        case PED_CAR_STOPPING:
        case PED_WALKING:
            return true;

        default:
            return false;
    }
}

/**
 * @brief Time left until the cars must be red (display bar P).
 *
 * While waiting, the orange phase still follows the running timer, so
 * it is added.
 *
 * @param[in] ped   Pedestrian crossing structure.
 * @param[in] cfg   Timing configuration.
 * @param     left  Reads the time left on a timer from the clock owner.
 * @param     now   Current tick value in ms.
 * @return Remaining pedestrianDelay in ms, or 0 when no request is waiting.
 */
uint32_t Pedestrian_RemainingRequest(const PedestrianCrossing *ped,
                                     const TimingConfig *cfg,
                                     TimerLeftFn left, uint32_t now)
{
    if (ped->state == PED_WAITING)
    {
        return left(&ped->stateTimer, now) + cfg->orangeDelay;
    }
    if (ped->state == PED_CAR_STOPPING)
    {
        return left(&ped->stateTimer, now);
    }
    return 0U;
}

/**
 * @brief Time left of the walk phase (display bar W).
 *
 * @param[in] ped   Pedestrian crossing structure.
 * @param     left  Reads the time left on a timer from the clock owner.
 * @param     now   Current tick value in ms.
 * @return Remaining walkingDelay in ms, or 0 outside the walk phase.
 */
uint32_t Pedestrian_RemainingWalk(const PedestrianCrossing *ped,
                                  TimerLeftFn left, uint32_t now)
{
    if (ped->state == PED_WALKING)
    {
        return left(&ped->stateTimer, now);
    }
    return 0U;
}

/* Private functions ---------------------------------------------------------*/

/**
 * @brief Index into the light mask tables for this crossing.
 *
 * @param[in] ped  Pedestrian crossing structure.
 * @return 1 for PL2, otherwise 0 (PL1).
 */
static uint8_t Pedestrian_Index(const PedestrianCrossing *ped)
{
    return (ped->crossing == PL2_SW) ? 1U : 0U;
}
