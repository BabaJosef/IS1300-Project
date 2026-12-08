/**
 * @file    cars.h
 * @brief   State machine and logic for Task 2:
 *          Car crossing.
 * @author  Bryan, Josef
 * @date    2026-12-08
 */

#ifndef INC_CARS_H_
#define INC_CARS_H_

#include "hardware.h"
#include "delay_timer.h"

/* Types ---------------------------------------------------------------------*/

/** States of the car crossing state machine. */
typedef enum
{
    CAR_VERTICAL_GREEN,
    CAR_VERTICAL_STOPPING,
    CAR_HORIZONTAL_STARTING,
    CAR_HORIZONTAL_GREEN,
    CAR_HORIZONTAL_STOPPING,
    CAR_VERTICAL_STARTING

} CarState;

/** Stores the current state and timing of the car crossing. */
typedef struct
{
    CarState state;

    DelayTimer stateTimer;    /**< Orange or green phase of the current state. */
    DelayTimer waitTimer;     /**< Longest wait for a car at red (R2.6). */

    bool waitingActive;
    bool verticalActive;
    bool horizontalActive;

    Debounce cars[4];

    /* Pedestrian requests (Task 3 only; all false in Task 2) */
    bool pedStopVertical;     /**< PL1 needs the vertical road stopped now. */
    bool pedHoldVertical;     /**< PL1 request active: keep vertical red. */
    bool pedStopHorizontal;   /**< PL2 needs the horizontal road stopped now. */
    bool pedHoldHorizontal;   /**< PL2 request active: keep horizontal red. */

} CarCrossing;

/* Functions -----------------------------------------------------------------*/

/* Initialization */
void CarCrossing_Init(CarCrossing *car, const TimingConfig *cfg, uint32_t now);
void CarCrossing_GetTimers(CarCrossing *car, DelayTimer *timers[2]);

/* Input handling */
void CarCrossing_HandleInputs(CarCrossing *car,
                              bool tl1, bool tl2,
                              bool tl3, bool tl4,
                              uint32_t now);

/* State machine */
void CarCrossing_UpdateState(CarCrossing *car,
                             const TimingConfig *cfg,
                             uint32_t now);

/* LED output */
uint32_t CarCrossing_GetLights(const CarCrossing *car);

/* Pedestrian coordination (Task 3) */
void CarCrossing_SetPedestrians(CarCrossing *car,
                                bool stopVertical, bool holdVertical,
                                bool stopHorizontal, bool holdHorizontal);
bool CarCrossing_IsVerticalStopped(const CarCrossing *car);
bool CarCrossing_IsHorizontalStopped(const CarCrossing *car);

/* Display (Task 4) */
uint32_t CarCrossing_RemainingGreen(const CarCrossing *car, TimerLeftFn left,
                                    uint32_t now, bool vertical);
uint32_t CarCrossing_RemainingRed(const CarCrossing *car, const TimingConfig *cfg,
                                  TimerLeftFn left, uint32_t now, bool vertical);

#endif /* INC_CARS_H_ */
