/**
 * @file    delay_timer.c
 * @brief   Delay timer requests for the traffic logic, and a software
 *          clock that serves them in the superloop and the unit tests.
 * @author  Bryan, Josef
 * @date    2026-12-08
 */

/* Includes ------------------------------------------------------------------*/

#include <stddef.h>
#include "delay_timer.h"
#include "hardware.h"

/* Public functions ----------------------------------------------------------*/

/**
 * @brief Initialize a delay timer as stopped.
 *
 * Leaves @c id alone: the clock owner sets it once, and a state machine
 * that re-initializes itself must keep its link to the real timer.
 *
 * @param[out] t         Delay timer.
 * @param      periodic  true for a timer that restarts itself (blink).
 */
void DelayTimer_Init(DelayTimer *t, bool periodic)
{
    if (t == NULL)
    {
        return;
    }

    t->duration  = 0U;
    t->periodic  = periodic;
    t->startReq  = false;
    t->stopReq   = false;
    t->expired   = false;
    t->running   = false;
    t->softStart = 0U;
}

/**
 * @brief Ask for the timer to be (re)started.
 *
 * The clock owner starts it after the logic update. A duration of 0
 * expires at once, so the logic sees it in the same update.
 *
 * @param[in,out] t         Delay timer.
 * @param         duration  Delay in ms.
 */
void DelayTimer_Start(DelayTimer *t, uint32_t duration)
{
    if (t == NULL)
    {
        return;
    }

    t->duration = duration;
    t->expired  = false;

    if (duration == 0U)
    {
        /* Nothing to wait for: stop any old run and report it expired */
        t->startReq = false;
        t->stopReq  = true;
        t->expired  = true;
        return;
    }

    t->startReq = true;
    t->stopReq  = false;
}

/**
 * @brief Ask for the timer to be stopped. Clears any expiry.
 *
 * @param[in,out] t  Delay timer.
 */
void DelayTimer_Stop(DelayTimer *t)
{
    if (t == NULL)
    {
        return;
    }

    t->startReq = false;
    t->stopReq  = true;
    t->expired  = false;
}

/**
 * @brief Check whether the timer has run out since it was started.
 *
 * @param[in] t  Delay timer.
 * @return True once the delay is over, until the next start or stop.
 */
bool DelayTimer_Expired(const DelayTimer *t)
{
    return (t != NULL) && t->expired;
}

/**
 * @brief Check and clear an expiry, for periodic timers.
 *
 * @param[in,out] t  Delay timer.
 * @return True once for every period that ran out.
 */
bool DelayTimer_TakeExpired(DelayTimer *t)
{
    if (t == NULL || !t->expired)
    {
        return false;
    }

    t->expired = false;
    return true;
}

/**
 * @brief Mark the timer as run out. Called by the clock owner only.
 *
 * @param[in,out] t  Delay timer.
 */
void DelayTimer_Expire(DelayTimer *t)
{
    if (t == NULL)
    {
        return;
    }

    t->expired = true;

    if (!t->periodic)
    {
        t->running = false;
    }
}

/**
 * @brief Software clock, step 1: mark the timers that have run out.
 *
 * Call before the logic update.
 *
 * @param[in,out] timers  Table of delay timers.
 * @param         count   Number of timers in the table.
 * @param         now     Current tick value in ms.
 */
void SoftTimer_Poll(DelayTimer *const timers[], uint8_t count, uint32_t now)
{
    for (uint8_t i = 0; i < count; i++)
    {
        DelayTimer *t = timers[i];

        if (t->running && Timer_Elapsed(t->softStart, now, t->duration))
        {
            DelayTimer_Expire(t);

            if (t->periodic)
            {
                t->softStart += t->duration;   /* next period, no drift */
            }
        }
    }
}

/**
 * @brief Software clock, step 2: carry out the start and stop requests.
 *
 * Call after the logic update, with the same tick value.
 *
 * @param[in,out] timers  Table of delay timers.
 * @param         count   Number of timers in the table.
 * @param         now     Current tick value in ms.
 */
void SoftTimer_Apply(DelayTimer *const timers[], uint8_t count, uint32_t now)
{
    for (uint8_t i = 0; i < count; i++)
    {
        DelayTimer *t = timers[i];

        if (t->stopReq)
        {
            t->running = false;
            t->stopReq = false;
        }

        if (t->startReq)
        {
            t->softStart = now;
            t->running   = true;
            t->startReq  = false;
        }
    }
}

/**
 * @brief Time a timer has left on the software clock.
 *
 * @param[in] t    Delay timer.
 * @param     now  Current tick value in ms.
 * @return Remaining time in ms, or 0 if the timer is not running.
 */
uint32_t SoftTimer_Left(const DelayTimer *t, uint32_t now)
{
    if (t == NULL || !t->running)
    {
        return 0U;
    }

    return Timer_Remaining(t->softStart, now, t->duration);
}
