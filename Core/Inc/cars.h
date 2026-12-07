/**
 * @file    cars.h
 * @brief   State machine and logic for Task 2:
 *          Car crossing.
 * @author  Bryan, Josef
 */

#ifndef INC_CARS_H_
#define INC_CARS_H_

#include "hardware.h"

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

    uint32_t stateStart;
    uint32_t waitingStart;

    bool waitingActive;
    bool verticalActive;
    bool horizontalActive;

    Debounce cars[4];

} CarCrossing;

/* Functions -----------------------------------------------------------------*/

/* Initialization */
void CarCrossing_Init(CarCrossing *car, uint32_t now);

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

#endif /* INC_CARS_H_ */
