/**
 * @file    cars.c
 * @brief   Implementation of Task 2: Car crossing.
 *
 * Every delay (orange, green, longest wait at red) is a DelayTimer.
 * The state machine starts a timer when it enters a state and moves on
 * when the timer has expired; it never measures time itself.
 * @author  Bryan, Josef
 * @date    2026-12-08
 */

/* Includes ------------------------------------------------------------------*/

#include <stddef.h>
#include "cars.h"

/* Private defines -----------------------------------------------------------*/

#define VERTICAL_RED       (TL1_RED    | TL3_RED)        /**< Red lights of the vertical road (TL1, TL3). */
#define VERTICAL_YELLOW    (TL1_YELLOW | TL3_YELLOW)     /**< Yellow lights of the vertical road. */
#define VERTICAL_GREEN     (TL1_GREEN  | TL3_GREEN)      /**< Green lights of the vertical road. */

#define HORIZONTAL_RED     (TL2_RED    | TL4_RED)        /**< Red lights of the horizontal road (TL2, TL4). */
#define HORIZONTAL_YELLOW  (TL2_YELLOW | TL4_YELLOW)     /**< Yellow lights of the horizontal road. */
#define HORIZONTAL_GREEN   (TL2_GREEN  | TL4_GREEN)      /**< Green lights of the horizontal road. */

/* Private variables ---------------------------------------------------------*/

/* Private function prototypes -----------------------------------------------*/

static bool CarCrossing_ShouldSwitch(CarCrossing *car,
                                    const TimingConfig *cfg,
                                    bool greenActive,
                                    bool redActive);
static void CarCrossing_Enter(CarCrossing *car, CarState next,
                              uint32_t duration);
static void CarCrossing_StopWaiting(CarCrossing *car);
static uint32_t CarCrossing_SwitchDelay(const TimingConfig *cfg);


/* Public functions ----------------------------------------------------------*/



/**
 * @brief Initialize the car crossing state machine.
 *
 * The vertical direction starts green and the
 * horizontal direction starts red. The green timer is started.
 *
 * @param[out] car  Car crossing structure.
 * @param[in]  cfg  Timing configuration.
 * @param      now  Current tick value in ms (for the debounce filters).
 */
void CarCrossing_Init(CarCrossing *car, const TimingConfig *cfg, uint32_t now)
{
    if (car == NULL || cfg == NULL)
    {
        return;
    }

    DelayTimer_Init(&car->stateTimer, false);
    DelayTimer_Init(&car->waitTimer, false);
    DelayTimer_Stop(&car->waitTimer);   /* in case it was running before a re-init */

    car->state = CAR_VERTICAL_GREEN;
    DelayTimer_Start(&car->stateTimer, cfg->greenDelay);

    car->waitingActive    = false;
    car->verticalActive   = false;
    car->horizontalActive = false;

    car->pedStopVertical   = false;
    car->pedHoldVertical   = false;
    car->pedStopHorizontal = false;
    car->pedHoldHorizontal = false;

    /* Initialize all four debounce filters */
    for (uint8_t i = 0; i < 4; i++)
    {
        Debounce_Init(&car->cars[i], false, now);
    }
}

/**
 * @brief List the car crossing's delay timers, for the clock owner.
 *
 * @param[in]  car     Car crossing structure.
 * @param[out] timers  [0] = state timer, [1] = wait timer.
 */
void CarCrossing_GetTimers(CarCrossing *car, DelayTimer *timers[2])
{
    timers[0] = &car->stateTimer;
    timers[1] = &car->waitTimer;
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

            /* Stay while PL2 needs the horizontal road red; otherwise
               switch for a PL1 request or for the cars (Task 2 rules) */
            if (!car->pedHoldHorizontal &&
                (car->pedStopVertical ||
                 CarCrossing_ShouldSwitch(car, cfg,
                                          car->verticalActive,
                                          car->horizontalActive)))
            {
                CarCrossing_StopWaiting(car);
                CarCrossing_Enter(car, CAR_VERTICAL_STOPPING, cfg->orangeDelay);
            }

            break;

        case CAR_VERTICAL_STOPPING:

            if (DelayTimer_Expired(&car->stateTimer))
            {
                CarCrossing_Enter(car, CAR_HORIZONTAL_STARTING, cfg->orangeDelay);
            }

            break;

        case CAR_HORIZONTAL_STARTING:

            if (DelayTimer_Expired(&car->stateTimer))
            {
                CarCrossing_Enter(car, CAR_HORIZONTAL_GREEN, cfg->greenDelay);
            }

            break;

        case CAR_HORIZONTAL_GREEN:

            /* Stay while PL1 needs the vertical road red; otherwise
               switch for a PL2 request or for the cars (Task 2 rules) */
            if (!car->pedHoldVertical &&
                (car->pedStopHorizontal ||
                 CarCrossing_ShouldSwitch(car, cfg,
                                          car->horizontalActive,
                                          car->verticalActive)))
            {
                CarCrossing_StopWaiting(car);
                CarCrossing_Enter(car, CAR_HORIZONTAL_STOPPING, cfg->orangeDelay);
            }

            break;

        case CAR_HORIZONTAL_STOPPING:

            if (DelayTimer_Expired(&car->stateTimer))
            {
                CarCrossing_Enter(car, CAR_VERTICAL_STARTING, cfg->orangeDelay);
            }

            break;

        case CAR_VERTICAL_STARTING:

            if (DelayTimer_Expired(&car->stateTimer))
            {
                CarCrossing_Enter(car, CAR_VERTICAL_GREEN, cfg->greenDelay);
            }

            break;

        default:

            CarCrossing_Init(car, cfg, now);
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

/**
 * @brief Pass the pedestrian requests to the car crossing (Task 3).
 *
 * @param[in,out] car             Car crossing structure.
 * @param         stopVertical    PL1 needs the vertical road stopped now.
 * @param         holdVertical    PL1 request active: keep vertical red.
 * @param         stopHorizontal  PL2 needs the horizontal road stopped now.
 * @param         holdHorizontal  PL2 request active: keep horizontal red.
 */
void CarCrossing_SetPedestrians(CarCrossing *car,
                                bool stopVertical, bool holdVertical,
                                bool stopHorizontal, bool holdHorizontal)
{
    car->pedStopVertical   = stopVertical;
    car->pedHoldVertical   = holdVertical;
    car->pedStopHorizontal = stopHorizontal;
    car->pedHoldHorizontal = holdHorizontal;
}

/**
 * @brief Check whether the vertical road is red and stays red for now.
 *
 * True only while the horizontal road is starting or green, so the
 * vertical lights cannot turn orange without the state changing first.
 *
 * @param[in] car  Car crossing structure.
 * @return True if pedestrians may cross the vertical road.
 */
bool CarCrossing_IsVerticalStopped(const CarCrossing *car)
{
    return (car->state == CAR_HORIZONTAL_STARTING) ||
           (car->state == CAR_HORIZONTAL_GREEN);
}

/**
 * @brief Check whether the horizontal road is red and stays red for now.
 *
 * @param[in] car  Car crossing structure.
 * @return True if pedestrians may cross the horizontal road.
 */
bool CarCrossing_IsHorizontalStopped(const CarCrossing *car)
{
    return (car->state == CAR_VERTICAL_STARTING) ||
           (car->state == CAR_VERTICAL_GREEN);
}

/**
 * @brief Time left before an idle green swaps direction (display bar G).
 *
 * @param[in] car       Car crossing structure.
 * @param     left      Reads the time left on a timer from the clock owner.
 * @param     now       Current tick value in ms.
 * @param     vertical  true for the vertical road, false for horizontal.
 * @return Time left on the green timer in ms while that road is green
 *         with no cars anywhere (R2.4), otherwise 0.
 */
uint32_t CarCrossing_RemainingGreen(const CarCrossing *car, TimerLeftFn left,
                                    uint32_t now, bool vertical)
{
    CarState green = vertical ? CAR_VERTICAL_GREEN : CAR_HORIZONTAL_GREEN;

    if (car->state == green && !car->verticalActive && !car->horizontalActive)
    {
        return left(&car->stateTimer, now);
    }
    return 0U;
}

/**
 * @brief Time left for cars waiting at red (display bar R).
 *
 * The wait timer runs until the switch starts; the two orange phases
 * that follow are added, so the bar reaches 0 when the car gets green.
 *
 * @param[in] car       Car crossing structure.
 * @param[in] cfg       Timing configuration.
 * @param     left      Reads the time left on a timer from the clock owner.
 * @param     now       Current tick value in ms.
 * @param     vertical  true for cars waiting on the vertical road.
 * @return Remaining redDelayMax in ms while cars on that road wait for
 *         busy green traffic (R2.6), otherwise 0.
 */
uint32_t CarCrossing_RemainingRed(const CarCrossing *car, const TimingConfig *cfg,
                                  TimerLeftFn left, uint32_t now, bool vertical)
{
    CarState otherGreen = vertical ? CAR_HORIZONTAL_GREEN : CAR_VERTICAL_GREEN;

    if (car->state == otherGreen && car->waitingActive &&
        !DelayTimer_Expired(&car->waitTimer))
    {
        return left(&car->waitTimer, now) +
               (cfg->redDelayMax - CarCrossing_SwitchDelay(cfg));
    }
    return 0U;
}

/* Private functions ---------------------------------------------------------*/

/**
 * @brief Determine whether the traffic direction should change.
 *
 * @param[in,out] car          Car crossing structure.
 * @param[in]     cfg          Timing configuration.
 * @param         greenActive  Cars present in the green direction.
 * @param         redActive    Cars present in the red direction.
 *
 * @return True if the traffic direction should change.
 */
static bool CarCrossing_ShouldSwitch(CarCrossing *car,
                                    const TimingConfig *cfg,
                                    bool greenActive,
                                    bool redActive)
{
    /* No cars waiting at red */
    if (!redActive)
    {
        CarCrossing_StopWaiting(car);

        /* No cars in either direction: swap when the green timer runs out */
        if (!greenActive)
        {
            return DelayTimer_Expired(&car->stateTimer);
        }

        /* Cars driving and nobody waiting */
        return false;
    }

    /* Cars waiting, but nobody driving */
    if (!greenActive)
    {
        CarCrossing_StopWaiting(car);

        return true;
    }

    /* Cars present in both directions: start the wait timer once */
    if (!car->waitingActive)
    {
        car->waitingActive = true;
        DelayTimer_Start(&car->waitTimer, CarCrossing_SwitchDelay(cfg));
    }

    return DelayTimer_Expired(&car->waitTimer);
}

/**
 * @brief Move to a new state and start its timer.
 *
 * @param[in,out] car       Car crossing structure.
 * @param         next      State to enter.
 * @param         duration  Length of the new state's phase, in ms.
 */
static void CarCrossing_Enter(CarCrossing *car, CarState next,
                              uint32_t duration)
{
    car->state = next;
    DelayTimer_Start(&car->stateTimer, duration);
}

/**
 * @brief Forget a waiting car and stop its wait timer.
 *
 * Only stops the timer when it was in use, so the clock owner is not
 * asked to stop an idle timer on every update.
 *
 * @param[in,out] car  Car crossing structure.
 */
static void CarCrossing_StopWaiting(CarCrossing *car)
{
    if (car->waitingActive)
    {
        car->waitingActive = false;
        DelayTimer_Stop(&car->waitTimer);
    }
}

/**
 * @brief Wait before starting the switch for a car at red (R2.6).
 *
 * The switch takes two orange phases, so it starts that much earlier
 * to give the waiting car green redDelayMax after it arrived.
 *
 * @param[in] cfg  Timing configuration.
 * @return redDelayMax - 2 * orangeDelay in ms, or 0 if that is negative.
 */
static uint32_t CarCrossing_SwitchDelay(const TimingConfig *cfg)
{
    if (cfg->orangeDelay <= cfg->redDelayMax / 2U)
    {
        return cfg->redDelayMax - 2U * cfg->orangeDelay;
    }
    return 0U;
}
