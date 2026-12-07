/**
 * @file    crossing.h
 * @brief   Task 3: complete crossing with the car crossing and both
 *          pedestrian crossings.
 * @author  Bryan, Josef
 * @date    2026-12-07
 */

#ifndef INC_CROSSING_H_
#define INC_CROSSING_H_

#include "hardware.h"
#include "cars.h"
#include "pedestrian.h"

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

void     Crossing_Init(TrafficCrossing *x, uint32_t now);
void     Crossing_Update(TrafficCrossing *x, const CrossingInputs *in,
                         const TimingConfig *cfg, uint32_t now);
uint32_t Crossing_GetLights(const TrafficCrossing *x);
void     Crossing_GetRemaining(const TrafficCrossing *x, const TimingConfig *cfg,
                               uint32_t now, uint32_t remaining[8]);

#endif /* INC_CROSSING_H_ */
