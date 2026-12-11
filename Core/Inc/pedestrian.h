/**
 * @file    pedestrian.h
 * @brief   State machine and logic for Task 1:
 *          Pedestrian crossing.
 * @author  Bryan, Josef
 * @date    2026-12-08
 */

#ifndef INC_PEDESTRIAN_H_
#define INC_PEDESTRIAN_H_

#include "hardware.h"
#include "delay_timer.h"

/* Types ---------------------------------------------------------------------*/

/** States of the pedestrian crossing state machine. */
typedef enum
{
    PED_IDLE,          /**< Pedestrian signal red, car signals green. */
    PED_WAITING,       /**< Request accepted, the indicator toggles. */
    PED_CAR_STOPPING,  /**< Car signals orange on their way to red. */
    PED_WALKING,       /**< Pedestrian signal green, car signals red. */
    PED_CAR_STARTING   /**< Pedestrian signal red, car signals orange on their way to green. */

} PedestrianState;

/** Stores the current state and timing of the pedestrian crossing. */
typedef struct
{
    PedestrianState state;  /**< Current state of the state machine. */

    uint8_t crossing;       /**< PL1_SW or PL2_SW. */

    DelayTimer stateTimer;  /**< Phase of the current state. */
    DelayTimer blinkTimer;  /**< Periodic: toggles the indicator (R1.2). */

    bool requestPending;    /**< A request was accepted and its cycle is not finished. */
    bool indicatorOn;       /**< The blue indicator light is on. */

    Debounce button;        /**< Debounce filter of the pedestrian button. */

} PedestrianCrossing;

/* Functions -----------------------------------------------------------------*/

/* Initialization */
void Pedestrian_Init(PedestrianCrossing *ped, uint8_t crossing, uint32_t now);
void Pedestrian_GetTimers(PedestrianCrossing *ped, DelayTimer *timers[2]);

/* Input handling */
void Pedestrian_HandleInput(PedestrianCrossing *ped,
                            bool raw, uint32_t now);

/* Indicator control */
void Pedestrian_UpdateIndicator(PedestrianCrossing *ped);

/* State machine */
void Pedestrian_UpdateState(PedestrianCrossing *ped,
                            const TimingConfig *cfg,
                            uint32_t now,
                            bool carsStopped);

/* LED output */
uint32_t Pedestrian_GetLights(const PedestrianCrossing *ped);
uint32_t Pedestrian_GetWalkLights(const PedestrianCrossing *ped);

/* Status for Task 3 and Task 4 */
bool     Pedestrian_IsActive(const PedestrianCrossing *ped);
bool     Pedestrian_IsWalking(const PedestrianCrossing *ped);
bool     Pedestrian_NeedsStop(const PedestrianCrossing *ped);
uint32_t Pedestrian_RemainingRequest(const PedestrianCrossing *ped,
                                     const TimingConfig *cfg,
                                     TimerLeftFn left, uint32_t now);
uint32_t Pedestrian_RemainingWalk(const PedestrianCrossing *ped,
                                  TimerLeftFn left, uint32_t now);

#endif /* INC_PEDESTRIAN_H_ */
