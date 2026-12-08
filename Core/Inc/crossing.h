/**
 * @file    crossing.h
 * @brief   Task 3: complete crossing with the car crossing and both
 *          pedestrian crossings.
 * @author  Bryan, Josef
 * @date    2026-12-08
 */

#ifndef INC_CROSSING_H_
#define INC_CROSSING_H_

#include "hardware.h"
#include "cars.h"
#include "pedestrian.h"

/* Defines -------------------------------------------------------------------*/

/** @name Positions in the crossing's timer table (Crossing_GetTimers).
 *  With FreeRTOS, a timer's position is also its event flag bit.
 *  @{
 */
#define TMR_ROAD_STATE  0U  /**< Car crossing: orange / green phase. */
#define TMR_ROAD_WAIT   1U  /**< Car crossing: longest wait at red. */
#define TMR_PL1_STATE   2U  /**< PL1: phase of the current state. */
#define TMR_PL1_BLINK   3U  /**< PL1: indicator blink (periodic). */
#define TMR_PL2_STATE   4U  /**< PL2: phase of the current state. */
#define TMR_PL2_BLINK   5U  /**< PL2: indicator blink (periodic). */
#define TMR_COUNT       6U  /**< Number of delay timers in the crossing. */
/** @} */

/* Types ---------------------------------------------------------------------*/

/** Raw input readings, true = car present / button pressed. */
typedef struct {
    bool car[4];   /**< Car switches TL1..TL4. */
    bool ped[2];   /**< Pedestrian buttons PL1, PL2. */
} CrossingInputs;

/** The whole crossing: one car crossing and two pedestrian crossings. */
typedef struct {
    CarCrossing        road;    /**< Car crossing (Task 2 logic). */
    PedestrianCrossing ped[2];  /**< [0] = PL1 across the vertical road,
                                     [1] = PL2 across the horizontal road. */
} TrafficCrossing;

/* Functions -----------------------------------------------------------------*/

void     Crossing_Init(TrafficCrossing *x, const TimingConfig *cfg, uint32_t now);
void     Crossing_GetTimers(TrafficCrossing *x, DelayTimer *timers[TMR_COUNT]);
void     Crossing_Update(TrafficCrossing *x, const CrossingInputs *in,
                         const TimingConfig *cfg, uint32_t now);
uint32_t Crossing_GetLights(const TrafficCrossing *x);
void     Crossing_GetRemaining(const TrafficCrossing *x, const TimingConfig *cfg,
                               TimerLeftFn left, uint32_t now,
                               uint32_t remaining[8]);
void     Crossing_GetBarTotals(const TimingConfig *cfg, uint32_t total[8]);

#endif /* INC_CROSSING_H_ */
