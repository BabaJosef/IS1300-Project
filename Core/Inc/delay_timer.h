/**
 * @file    delay_timer.h
 * @brief   The state machines' view of one delay timer.
 *
 * The traffic logic never measures time itself. When it needs a delay
 * it asks for a timer to be started, and later checks whether that
 * timer has expired. Who owns the clock depends on how the program runs:
 *
 * - With FreeRTOS, each DelayTimer is backed by a FreeRTOS software
 *   timer (see freertos.c). The RTOS clock decides when it expires.
 * - In the superloop and in the unit tests, the SoftTimer_ functions
 *   below play the same role using the tick count.
 *
 * Both follow the same two steps around every logic update:
 * mark the timers that ran out (poll / dispatch), run the logic, then
 * carry out the start and stop requests the logic made (apply).
 *
 * @author  Bryan, Josef
 * @date    2026-12-08
 */

#ifndef INC_DELAY_TIMER_H_
#define INC_DELAY_TIMER_H_

#include <stdint.h>
#include <stdbool.h>

/* Types ---------------------------------------------------------------------*/

/** One delay timer as the traffic logic sees it. */
typedef struct
{
    uint32_t duration;   /**< Length of the current run, in ms. */
    bool     periodic;   /**< Restarts itself after every expiry (blink). */
    bool     startReq;   /**< The logic asks the clock owner to (re)start it. */
    bool     stopReq;    /**< The logic asks the clock owner to stop it. */
    bool     expired;    /**< Ran out. Stays set until the next start or stop. */
    bool     running;    /**< Counting down (set by the clock owner). */
    uint8_t  id;         /**< Position in the timer table, set by the clock owner. */
    uint32_t softStart;  /**< Start tick, used only by the SoftTimer_ functions. */
} DelayTimer;

/** Returns how many ms a running timer has left (0 if it is not running). */
typedef uint32_t (*TimerLeftFn)(const DelayTimer *t, uint32_t now);

/* Functions -----------------------------------------------------------------*/

/* Used by the traffic logic */
void DelayTimer_Init(DelayTimer *t, bool periodic);
void DelayTimer_Start(DelayTimer *t, uint32_t duration);
void DelayTimer_Stop(DelayTimer *t);
bool DelayTimer_Expired(const DelayTimer *t);
bool DelayTimer_TakeExpired(DelayTimer *t);

/* Used by the clock owner (FreeRTOS shell or SoftTimer_) */
void DelayTimer_Expire(DelayTimer *t);

/* Software clock for the superloop and the unit tests */
void     SoftTimer_Poll(DelayTimer *const timers[], uint8_t count, uint32_t now);
void     SoftTimer_Apply(DelayTimer *const timers[], uint8_t count, uint32_t now);
uint32_t SoftTimer_Left(const DelayTimer *t, uint32_t now);

#endif /* INC_DELAY_TIMER_H_ */
