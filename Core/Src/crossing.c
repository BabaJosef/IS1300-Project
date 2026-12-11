/**
 * @file    crossing.c
 * @brief   Task 3: coordinates the car crossing and both pedestrian
 *          crossings.
 *
 * PL1 crosses the vertical road and PL2 the horizontal road. A pedestrian
 * request asks the car crossing to stop the road it crosses, and keeps
 * that road red until the walk phase ends. A pedestrian light only turns
 * green when its road is red and the other crossing is not walking, so
 * only one crossing is green at a time (R3.3). Right-turning cars are not
 * stopped for pedestrians (R3.5): they must give way.
 *
 * @author  Bryan, Josef
 * @date    2026-12-08
 */

/* Includes ------------------------------------------------------------------*/
#include "crossing.h"

/* Public functions ----------------------------------------------------------*/

/**
 * @brief  Initialise the whole crossing.
 *
 * Vertical road green, horizontal red, both pedestrian crossings red.
 *
 * @param[out] x    Crossing to initialise.
 * @param[in]  cfg  Timing configuration.
 * @param      now  Current tick, in ms.
 */
void Crossing_Init(TrafficCrossing *x, const TimingConfig *cfg, uint32_t now)
{
    CarCrossing_Init(&x->road, cfg, now);
    Pedestrian_Init(&x->ped[0], PL1_SW, now);
    Pedestrian_Init(&x->ped[1], PL2_SW, now);
}

/**
 * @brief  List all delay timers of the crossing, for the clock owner.
 *
 * Positions are the TMR_ defines in crossing.h.
 *
 * @param[in]  x       Crossing.
 * @param[out] timers  TMR_COUNT pointers to the crossing's timers.
 */
void Crossing_GetTimers(TrafficCrossing *x, DelayTimer *timers[TMR_COUNT])
{
    CarCrossing_GetTimers(&x->road, &timers[TMR_ROAD_STATE]);
    Pedestrian_GetTimers(&x->ped[0], &timers[TMR_PL1_STATE]);
    Pedestrian_GetTimers(&x->ped[1], &timers[TMR_PL2_STATE]);
}

/**
 * @brief  Run one step of the whole crossing.
 *
 * Feeds the inputs in, passes pedestrian requests to the car crossing,
 * steps the car crossing, then lets each pedestrian crossing walk only
 * when its road is stopped.
 *
 * @param[in,out] x    Crossing to update.
 * @param[in]     in   Raw input readings.
 * @param[in]     cfg  Timing configuration.
 * @param         now  Current tick, in ms.
 */
void Crossing_Update(TrafficCrossing *x, const CrossingInputs *in,
                     const TimingConfig *cfg, uint32_t now)
{
    PedestrianCrossing *p1 = &x->ped[0];
    PedestrianCrossing *p2 = &x->ped[1];

    /* Inputs */
    CarCrossing_HandleInputs(&x->road, in->car[0], in->car[1],
                             in->car[2], in->car[3], now);
    Pedestrian_HandleInput(p1, in->ped[0], now);
    Pedestrian_HandleInput(p2, in->ped[1], now);

    /* PL1 needs the vertical road stopped, PL2 the horizontal road */
    CarCrossing_SetPedestrians(&x->road,
                               Pedestrian_NeedsStop(p1), Pedestrian_IsActive(p1),
                               Pedestrian_NeedsStop(p2), Pedestrian_IsActive(p2));
    CarCrossing_UpdateState(&x->road, cfg, now);

    /* A crossing may walk only when its road is stopped and the other is not walking */
    Pedestrian_UpdateState(p1, cfg, now,
                           CarCrossing_IsVerticalStopped(&x->road) && !Pedestrian_IsWalking(p2));
    Pedestrian_UpdateState(p2, cfg, now,
                           CarCrossing_IsHorizontalStopped(&x->road) && !Pedestrian_IsWalking(p1));

    Pedestrian_UpdateIndicator(p1);
    Pedestrian_UpdateIndicator(p2);
}

/**
 * @brief  LED pattern for the whole crossing.
 *
 * Car lights come from the car crossing; each pedestrian crossing adds
 * only its own pedestrian lights.
 *
 * @param[in] x  Crossing.
 * @return LED bit pattern for SR_Write().
 */
uint32_t Crossing_GetLights(const TrafficCrossing *x)
{
    return CarCrossing_GetLights(&x->road)
         | Pedestrian_GetWalkLights(&x->ped[0])
         | Pedestrian_GetWalkLights(&x->ped[1]);
}

/**
 * @brief  Remaining waiting times for the Task 4 display.
 *
 * Order: P1 W1 P2 W2 G1 R1 G2 R2, where P = pedestrianDelay,
 * W = walkingDelay, G = greenDelay, R = redDelayMax, 1 = PL1 / vertical
 * road and 2 = PL2 / horizontal road. A timer that is not running gives 0.
 * The times are read from the clock owner's timers through @p left.
 *
 * @param[in]  x          Crossing.
 * @param[in]  cfg        Timing configuration.
 * @param      left       Reads the time left on a timer (RTOS or software clock).
 * @param      now        Current tick, in ms.
 * @param[out] remaining  Eight remaining times, in ms.
 */
void Crossing_GetRemaining(const TrafficCrossing *x, const TimingConfig *cfg,
                           TimerLeftFn left, uint32_t now,
                           uint32_t remaining[8])
{
    remaining[0] = Pedestrian_RemainingRequest(&x->ped[0], cfg, left, now);
    remaining[1] = Pedestrian_RemainingWalk(&x->ped[0], left, now);
    remaining[2] = Pedestrian_RemainingRequest(&x->ped[1], cfg, left, now);
    remaining[3] = Pedestrian_RemainingWalk(&x->ped[1], left, now);
    remaining[4] = CarCrossing_RemainingGreen(&x->road, left, now, true);
    remaining[5] = CarCrossing_RemainingRed(&x->road, cfg, left, now, true);
    remaining[6] = CarCrossing_RemainingGreen(&x->road, left, now, false);
    remaining[7] = CarCrossing_RemainingRed(&x->road, cfg, left, now, false);
}

/**
 * @brief  Full length of each display bar, in the same order as
 *         Crossing_GetRemaining().
 *
 * @param[in]  cfg    Timing configuration.
 * @param[out] total  Eight full times, in ms.
 */
void Crossing_GetBarTotals(const TimingConfig *cfg, uint32_t total[8])
{
    total[0] = cfg->pedestrianDelay;
    total[1] = cfg->walkingDelay;
    total[2] = cfg->pedestrianDelay;
    total[3] = cfg->walkingDelay;
    total[4] = cfg->greenDelay;
    total[5] = cfg->redDelayMax;
    total[6] = cfg->greenDelay;
    total[7] = cfg->redDelayMax;
}
