/**
 * @file    test.c
 * @brief   Unit tests, run on the target and reported over UART2.
 * @author  Bryan, Josef
 * @date    2026-12-04
 */

/* Includes ------------------------------------------------------------------*/
#include <stdio.h>
#include <stdint.h>
#include "test.h"
#include "hardware.h"
#include "crossing.h"
#include "display.h"

/* Private defines -----------------------------------------------------------*/

/** Count a test; print PASS or FAIL with its description. */
#define CHECK(desc, cond)                                               \
    do {                                                                \
        testsRun++;                                                     \
        if (cond) {                                                     \
            printf("  PASS  %s\r\n", (desc));                           \
        } else {                                                        \
            testsFailed++;                                              \
            printf("  FAIL  %s  [%s]  (%s:%d)\r\n",                     \
                   (desc), #cond, __FILE__, __LINE__);                  \
        }                                                               \
    } while (0)

/** Print a suite's name, then run it. */
#define RUN_SUITE(fn)                     \
    do {                                  \
        printf("\r\n[%s]\r\n", #fn);      \
        fn();                             \
    } while (0)

/** Step of the Task 3 simulation, in ms: the real control period (Task 3 RTOS design). */
#define CONTROL_STEP_MS  10U

/** Largest value the Task 5 UART protocol can carry (16-bit). */
#define MAX_CONFIG_VALUE_MS  65535U

/* Private variables ---------------------------------------------------------*/
static int testsRun    = 0;  /**< Checks executed in this run. */
static int testsFailed = 0;  /**< Checks that failed in this run. */

/* Private functions ---------------------------------------------------------*/

/**
 * @brief  True if a timing value is non-zero and fits the UART protocol.
 */
static bool ValueInRange(uint32_t value)
{
    return (value > 0U) && (value <= MAX_CONFIG_VALUE_MS);
}

/**
 * @brief  Config_SetDefaults gives usable, consistent values.
 */
static void Test_ConfigSetDefaults(void)
{
    TimingConfig cfg = {0};
    Config_SetDefaults(&cfg);

    CHECK("toggleFreq is 1..65535 ms",      ValueInRange(cfg.toggleFreq));
    CHECK("pedestrianDelay is 1..65535 ms", ValueInRange(cfg.pedestrianDelay));
    CHECK("walkingDelay is 1..65535 ms",    ValueInRange(cfg.walkingDelay));
    CHECK("orangeDelay is 1..65535 ms",     ValueInRange(cfg.orangeDelay));
    CHECK("greenDelay is 1..65535 ms",      ValueInRange(cfg.greenDelay));
    CHECK("redDelayMax is 1..65535 ms",     ValueInRange(cfg.redDelayMax));

    CHECK("orange phase fits inside pedestrianDelay (R1.3, R1.6)",
          cfg.orangeDelay < cfg.pedestrianDelay);
    CHECK("indicator toggles before crossing turns green (R1.2)",
          cfg.toggleFreq < cfg.pedestrianDelay);

    Config_SetDefaults(NULL);
    CHECK("NULL config pointer returns safely", true);  /* reaching this line is the pass */
}

/**
 * @brief  Timer_Elapsed at the boundary, with zero duration and across the tick wrap.
 */
static void Test_TimerElapsed(void)
{
    CHECK("true exactly at duration",
          Timer_Elapsed(1000U, 3000U, 2000U) == true);
    CHECK("false 1 ms before duration",
          Timer_Elapsed(1000U, 2999U, 2000U) == false);
    CHECK("zero duration is elapsed immediately",
          Timer_Elapsed(1000U, 1000U, 0U) == true);
    CHECK("elapsed across tick wrap (272 ms of 200 ms)",
          Timer_Elapsed(0xFFFFFF00U, 0x10U, 200U) == true);
    CHECK("not elapsed across tick wrap (272 ms of 300 ms)",
          Timer_Elapsed(0xFFFFFF00U, 0x10U, 300U) == false);
}

/**
 * @brief  Debounce: accept at exactly DEBOUNCE_MS, ignore bounce, one press = one event.
 */
static void Test_Debounce(void)
{
    Debounce db;

    Debounce_Init(&db, false, 100U);
    CHECK("starts in the initial state",
          Debounce_Update(&db, false, 100U) == false);
    CHECK("no press reported at start",
          Debounce_Pressed(&db) == false);

    CHECK("press not accepted immediately",
          Debounce_Update(&db, true, 200U) == false);
    CHECK("press not accepted at 19 ms",
          Debounce_Update(&db, true, 219U) == false);
    CHECK("press accepted at exactly 20 ms",
          Debounce_Update(&db, true, 220U) == true);
    CHECK("accepted press is reported once",
          Debounce_Pressed(&db) == true);

    CHECK("held button stays pressed",
          Debounce_Update(&db, true, 230U) == true);
    CHECK("held button gives no second press",
          Debounce_Pressed(&db) == false);

    Debounce_Update(&db, false, 300U);
    CHECK("release accepted after 20 ms",
          Debounce_Update(&db, false, 320U) == false);
    CHECK("release is not reported as a press",
          Debounce_Pressed(&db) == false);

    CHECK("glitch start not accepted",
          Debounce_Update(&db, true, 400U) == false);
    CHECK("15 ms glitch not accepted",
          Debounce_Update(&db, true, 415U) == false);
    CHECK("glitch end leaves state released",
          Debounce_Update(&db, false, 416U) == false);
    CHECK("glitch gives no press",
          Debounce_Pressed(&db) == false);

    Debounce_Update(&db, true,  500U);
    Debounce_Update(&db, false, 505U);
    Debounce_Update(&db, true,  510U);
    CHECK("bounce restarts timer: not accepted 15 ms after last change",
          Debounce_Update(&db, true, 525U) == false);
    CHECK("bounce restarts timer: accepted 20 ms after last change",
          Debounce_Update(&db, true, 530U) == true);

    Debounce_Init(&db, false, 0xFFFFFFF0U);
    Debounce_Update(&db, true, 0xFFFFFFF0U);
    CHECK("press accepted across tick wrap",
          Debounce_Update(&db, true, 0x00000004U) == true);

    CHECK("NULL filter reports no press",
          Debounce_Pressed(NULL) == false);
}

/**
 * @brief  Timer_Remaining counts down to 0 and survives the tick wrap.
 */
static void Test_TimerRemaining(void)
{
    CHECK("full time left at the start",
          Timer_Remaining(1000U, 1000U, 2000U) == 2000U);
    CHECK("half time left halfway",
          Timer_Remaining(1000U, 2000U, 2000U) == 1000U);
    CHECK("0 left exactly at the end",
          Timer_Remaining(1000U, 3000U, 2000U) == 0U);
    CHECK("0 left after the end",
          Timer_Remaining(1000U, 9000U, 2000U) == 0U);
    CHECK("correct across the tick wrap (272 ms of 300 ms)",
          Timer_Remaining(0xFFFFFF00U, 0x10U, 300U) == 28U);
}

/**
 * @brief  Brightness is proportional to the potentiometer (R4.1).
 */
static void Test_Brightness(void)
{
    CHECK("pot at 0 gives LEDs off",
          Brightness_FromAdc(0U) == 0U);
    CHECK("pot at maximum gives full brightness",
          Brightness_FromAdc(ADC_MAX) == LED_PWM_FULL);
    CHECK("pot halfway gives half brightness",
          Brightness_FromAdc(2048U) == 500U);
    CHECK("reading above maximum is clamped to full",
          Brightness_FromAdc(5000U) == LED_PWM_FULL);
}

/**
 * @brief  Display bars shrink in proportion to the time left (R4.2).
 */
static void Test_DisplayBarHeight(void)
{
    CHECK("full time gives a full bar",
          Display_BarHeight(3000U, 3000U, 52U) == 52U);
    CHECK("half time gives a half bar",
          Display_BarHeight(1500U, 3000U, 52U) == 26U);
    CHECK("no time left gives an empty bar",
          Display_BarHeight(0U, 3000U, 52U) == 0U);
    CHECK("zero total gives an empty bar",
          Display_BarHeight(100U, 0U, 52U) == 0U);
}

/**
 * @brief  Task 3 safety: one minute of scripted traffic, checked every 10 ms.
 *
 * PL1 is pressed while the vertical road is green, PL2 while PL1 is
 * still being served, then cars arrive on both roads and PL2 is pressed
 * again. At every step the lights are checked against the safety rules;
 * the checks below report whether any step broke them.
 */
static void Test_CrossingSafety(void)
{
    TimingConfig    cfg;
    TrafficCrossing x;
    CrossingInputs  in = {0};
    bool     safe      = true;
    bool     oneWalk   = true;
    bool     p1Walked  = false;
    bool     p2Walked  = false;
    uint32_t p1RedAt   = 0U;

    Config_SetDefaults(&cfg);
    Crossing_Init(&x, 0U);

    for (uint32_t t = 0U; t < 60000U; t += CONTROL_STEP_MS) {
        in.ped[0] = (t >= 1000U && t < 1100U);
        in.ped[1] = (t >= 2000U && t < 2100U) || (t >= 30000U && t < 30100U);
        in.car[0] = (t >= 15000U && t < 40000U);
        in.car[1] = (t >= 20000U && t < 50000U);

        Crossing_Update(&x, &in, &cfg, t);

        uint32_t l    = Crossing_GetLights(&x);
        bool     vRed = ((l & TL1_RED) != 0U) && ((l & TL3_RED) != 0U);
        bool     hRed = ((l & TL2_RED) != 0U) && ((l & TL4_RED) != 0U);
        bool     w1   = (l & PL1_GREEN) != 0U;
        bool     w2   = (l & PL2_GREEN) != 0U;

        if ((w1 && !vRed) || (w2 && !hRed) || (!vRed && !hRed)) {
            safe = false;
        }
        if (w1 && w2) {
            oneWalk = false;
        }
        p1Walked = p1Walked || w1;
        p2Walked = p2Walked || w2;
        if (p1RedAt == 0U && t > 1000U && vRed) {
            p1RedAt = t;
        }
    }

    CHECK("pedestrian green only on a red road, roads never both moving (R1.5, R2.2)", safe);
    CHECK("only one pedestrian crossing green at a time (R3.3)", oneWalk);
    CHECK("PL1 request is served", p1Walked);
    CHECK("PL2 requests are served", p2Walked);
    CHECK("vertical road red pedestrianDelay after the accepted PL1 press (R1.3)",
          p1RedAt == 1000U + DEBOUNCE_MS + cfg.pedestrianDelay);
}

/**
 * @brief  Josef: Config_SetDefaults sets the agreed default values.
 */
static void Test_JosefConfigDefaults(void)
{
    TimingConfig cfg = {0};
    Config_SetDefaults(&cfg);

    CHECK("toggleFreq default is 500 ms",       cfg.toggleFreq      == 500U);
    CHECK("pedestrianDelay default is 3000 ms", cfg.pedestrianDelay == 3000U);
    CHECK("walkingDelay default is 5000 ms",    cfg.walkingDelay    == 5000U);
    CHECK("orangeDelay default is 2000 ms",     cfg.orangeDelay     == 2000U);
    CHECK("greenDelay default is 6000 ms",      cfg.greenDelay      == 6000U);
    CHECK("redDelayMax default is 10000 ms",    cfg.redDelayMax     == 10000U);
}

/**
 * @brief  Josef: Timer_Elapsed before, at and after the duration, and across the wrap.
 */
static void Test_JosefTimerElapsed(void)
{
    CHECK("not elapsed halfway",               !Timer_Elapsed(100U, 150U, 100U));
    CHECK("elapsed exactly at duration",        Timer_Elapsed(100U, 200U, 100U));
    CHECK("elapsed after duration",             Timer_Elapsed(100U, 250U, 100U));
    CHECK("zero duration elapsed immediately",  Timer_Elapsed(100U, 100U, 0U));
    CHECK("elapsed across wrap (100 of 100 ms)", Timer_Elapsed(UINT32_MAX - 49U, 50U, 100U));
    CHECK("not elapsed across wrap (99 of 100 ms)", !Timer_Elapsed(UINT32_MAX - 49U, 49U, 100U));
}

/**
 * @brief  Josef: Debounce_Init sets every field, for both starting states.
 */
static void Test_JosefDebounceInit(void)
{
    Debounce db = {0};

    Debounce_Init(&db, false, 100U);
    CHECK("init released: stable false",     db.stable == false);
    CHECK("init released: lastRaw false",    db.lastRaw == false);
    CHECK("init released: changedAt = now",  db.changedAt == 100U);
    CHECK("init released: no press",         db.rose == false);

    Debounce_Init(&db, true, 200U);
    CHECK("init pressed: stable true",       db.stable == true);
    CHECK("init pressed: lastRaw true",      db.lastRaw == true);
    CHECK("init pressed: changedAt = now",   db.changedAt == 200U);
    CHECK("init pressed: no press event",    db.rose == false);

    Debounce_Init(NULL, false, 0U);
    CHECK("init with NULL returns safely", true);  /* reaching this line is the pass */
}

/**
 * @brief  Josef: Debounce_Update through a bounce, a press and a release.
 */
static void Test_JosefDebounceUpdate(void)
{
    Debounce db;
    Debounce_Init(&db, false, 0U);

    CHECK("released at start",                   !Debounce_Update(&db, false, 0U));
    CHECK("press at 10 ms not yet accepted",     !Debounce_Update(&db, true, 10U));
    CHECK("bounce back at 15 ms",                !Debounce_Update(&db, false, 15U));
    CHECK("pressed again at 20 ms",              !Debounce_Update(&db, true, 20U));
    CHECK("1 ms before debounce time",           !Debounce_Update(&db, true, 20U + DEBOUNCE_MS - 1U));
    CHECK("accepted at debounce time",            Debounce_Update(&db, true, 20U + DEBOUNCE_MS));
    CHECK("release not yet accepted",             Debounce_Update(&db, false, 100U));
    CHECK("release accepted after debounce time", !Debounce_Update(&db, false, 100U + DEBOUNCE_MS));
    CHECK("NULL filter reads as released",       !Debounce_Update(NULL, true, 0U));
}

/**
 * @brief  Josef: Debounce_Pressed reports each accepted press once.
 */
static void Test_JosefDebouncePressed(void)
{
    Debounce db;
    Debounce_Init(&db, false, 0U);

    CHECK("no press at start", !Debounce_Pressed(&db));

    Debounce_Update(&db, true, 10U);
    CHECK("press not yet accepted", !Debounce_Pressed(&db));

    Debounce_Update(&db, true, 10U + DEBOUNCE_MS);
    CHECK("press accepted", Debounce_Pressed(&db));

    Debounce_Update(&db, true, 100U);
    CHECK("held button gives no second press", !Debounce_Pressed(&db));

    Debounce_Update(&db, false, 200U);
    Debounce_Update(&db, false, 200U + DEBOUNCE_MS);
    CHECK("release is not a press", !Debounce_Pressed(&db));

    Debounce_Update(&db, true, 300U);
    Debounce_Update(&db, true, 300U + DEBOUNCE_MS);
    CHECK("second press accepted", Debounce_Pressed(&db));
}

/* Public functions ----------------------------------------------------------*/

/**
 * @brief  Run every test suite and print a summary over UART2.
 */
void Test_RunAll(void)
{
    testsRun = 0;
    testsFailed = 0;

    printf("\r\n--- Running tests ---\r\n");
    RUN_SUITE(Test_ConfigSetDefaults);
    RUN_SUITE(Test_TimerElapsed);
    RUN_SUITE(Test_Debounce);
    RUN_SUITE(Test_TimerRemaining);
    RUN_SUITE(Test_Brightness);
    RUN_SUITE(Test_DisplayBarHeight);
    RUN_SUITE(Test_CrossingSafety);
    RUN_SUITE(Test_JosefConfigDefaults);
    RUN_SUITE(Test_JosefTimerElapsed);
    RUN_SUITE(Test_JosefDebounceInit);
    RUN_SUITE(Test_JosefDebounceUpdate);
    RUN_SUITE(Test_JosefDebouncePressed);
    printf("\r\n%d run, %d failed\r\n", testsRun, testsFailed);
}
