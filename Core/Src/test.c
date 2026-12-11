/**
 * @file    test.c
 * @brief   Unit tests for the traffic light project.
 *
 * All tests run from Test_RunAll() and print PASS or FAIL with a short
 * description over UART2, followed by a summary. The tests call the same
 * functions the program uses, with made-up inputs and times, so they need
 * no hardware. The manual hardware tests are in hwtest.c.
 *
 * Time-based tests step through time in CONTROL_STEP_MS steps, the same
 * period the control loop uses. The state machines' delay timers run on
 * the software clock (SoftTimer_), which follows the same poll, update,
 * apply order as the FreeRTOS timers on the target. Some tests instead
 * fire timer expiries directly with DelayTimer_Expire(), as the RTOS
 * timer callback does.
 *
 * @author  Bryan, Josef
 * @date    2026-12-08
 */

/* Includes ------------------------------------------------------------------*/
#include <stdio.h>
#include <stdint.h>
#include "test.h"
#include "hardware.h"
#include "delay_timer.h"
#include "pedestrian.h"
#include "cars.h"
#include "crossing.h"
#include "display.h"

/* Private defines -----------------------------------------------------------*/

/** Count a test; print PASS or FAIL with its description. */
#define CHECK(desc, cond)                                               \
    do                                                                  \
    {                                                                   \
        testsRun++;                                                     \
        if (cond)                                                       \
        {                                                               \
            printf("  PASS  %s\r\n", (desc));                           \
        }                                                               \
        else                                                            \
        {                                                               \
            testsFailed++;                                              \
            printf("  FAIL  %s  [%s]  (%s:%d)\r\n",                     \
                   (desc), #cond, __FILE__, __LINE__);                  \
        }                                                               \
    } while (0)

/** Print a suite's name, then run it. */
#define RUN_SUITE(fn)                                                   \
    do                                                                  \
    {                                                                   \
        printf("\r\n[%s]\r\n", #fn);                                    \
        fn();                                                           \
    } while (0)

/** Time step of the simulated tests, in ms (the control period). */
#define CONTROL_STEP_MS      10U

/** Largest timing value that is accepted, in ms (16-bit). */
#define MAX_CONFIG_VALUE_MS  65535U

/* Light colours decoded from an LED pattern, for the time-based tests. */
#define COLOUR_RED     'R'   /**< The red light is on. */
#define COLOUR_YELLOW  'Y'   /**< The yellow (orange) light is on. */
#define COLOUR_GREEN   'G'   /**< The green light is on. */
#define COLOUR_OFF     '-'   /**< No light is on. */

/* Private variables ---------------------------------------------------------*/

static int testsRun    = 0;  /**< Checks executed in this run. */
static int testsFailed = 0;  /**< Checks that failed in this run. */

/* Private function prototypes -----------------------------------------------*/

static bool ValueInRange(uint32_t value);
static char Colour(uint32_t lights, uint32_t red, uint32_t yellow, uint32_t green);
static void Step_Pedestrian(PedestrianCrossing *ped, const TimingConfig *cfg,
                            bool button, bool carsStopped, uint32_t now);
static void Step_Car(CarCrossing *car, const TimingConfig *cfg,
                     bool vertical, bool horizontal, uint32_t now);
static void Step_Crossing(TrafficCrossing *x, const CrossingInputs *in,
                          const TimingConfig *cfg, uint32_t now);

/* Public functions ----------------------------------------------------------*/

/**
 * @brief  Run every test suite and print a summary over UART2.
 */
void Test_RunAll(void)
{
    testsRun    = 0;
    testsFailed = 0;

    printf("\r\n--- Running tests ---\r\n");

    /* Configuration and timing */
    RUN_SUITE(Test_Config_SetDefaults);
    RUN_SUITE(Test_Timer_Elapsed);
    RUN_SUITE(Test_Timer_Remaining);

    /* Delay timers */
    RUN_SUITE(Test_DelayTimer_Requests);
    RUN_SUITE(Test_SoftTimer_OneShot);
    RUN_SUITE(Test_SoftTimer_Periodic);

    /* Debounce */
    RUN_SUITE(Test_Debounce_Init);
    RUN_SUITE(Test_Debounce_Update);
    RUN_SUITE(Test_Debounce_Pressed);

    /* Brightness and display (Task 4) */
    RUN_SUITE(Test_Brightness_FromAdc);
    RUN_SUITE(Test_Display_BarHeight);

    /* Pedestrian crossing (Task 1) */
    RUN_SUITE(Test_Pedestrian_Init);
    RUN_SUITE(Test_Pedestrian_Request);
    RUN_SUITE(Test_Pedestrian_Indicator);
    RUN_SUITE(Test_Pedestrian_IgnoresPressDuringCycle);
    RUN_SUITE(Test_Pedestrian_WaitsForCars);
    RUN_SUITE(Test_Pedestrian_SecondCrossing);
    RUN_SUITE(Test_Pedestrian_Remaining);
    RUN_SUITE(Test_Pedestrian_TimerEvents);

    /* Car crossing (Task 2) */
    RUN_SUITE(Test_CarCrossing_Init);
    RUN_SUITE(Test_CarCrossing_NoCars);
    RUN_SUITE(Test_CarCrossing_StaysGreen);
    RUN_SUITE(Test_CarCrossing_Immediate);
    RUN_SUITE(Test_CarCrossing_MaxWait);
    RUN_SUITE(Test_CarCrossing_Safety);
    RUN_SUITE(Test_CarCrossing_Remaining);
    RUN_SUITE(Test_CarCrossing_TimerEvents);

    /* Complete crossing (Task 3) */
    RUN_SUITE(Test_Crossing_Safety);
    RUN_SUITE(Test_Crossing_Remaining);
    RUN_SUITE(Test_Crossing_Timers);

    printf("\r\n%d run, %d failed\r\n", testsRun, testsFailed);
}

/* --- Configuration and timing ----------------------------------------------*/

/**
 * @brief  Config_SetDefaults sets the agreed values, which also meet the
 *         rules between them.
 */
void Test_Config_SetDefaults(void)
{
    TimingConfig cfg = {0};

    Config_SetDefaults(&cfg);

    /* Agreed default values */
    CHECK("toggleFreq default is 500 ms",       cfg.toggleFreq      == 500U);
    CHECK("pedestrianDelay default is 3000 ms", cfg.pedestrianDelay == 3000U);
    CHECK("walkingDelay default is 5000 ms",    cfg.walkingDelay    == 5000U);
    CHECK("orangeDelay default is 2000 ms",     cfg.orangeDelay     == 2000U);
    CHECK("greenDelay default is 6000 ms",      cfg.greenDelay      == 6000U);
    CHECK("redDelayMax default is 10000 ms",    cfg.redDelayMax     == 10000U);

    /* Every value is non-zero and fits in 16 bits */
    CHECK("all values are 1..65535 ms",
          ValueInRange(cfg.toggleFreq)  && ValueInRange(cfg.pedestrianDelay) &&
          ValueInRange(cfg.walkingDelay) && ValueInRange(cfg.orangeDelay) &&
          ValueInRange(cfg.greenDelay)  && ValueInRange(cfg.redDelayMax));

    /* Rules between the values */
    CHECK("orange phase fits inside pedestrianDelay (R1.3, R1.6)",
          cfg.orangeDelay < cfg.pedestrianDelay);
    CHECK("indicator toggles before the crossing turns green (R1.2)",
          cfg.toggleFreq < cfg.pedestrianDelay);

    /* NULL pointer handling: reaching the check is the pass */
    Config_SetDefaults(NULL);
    CHECK("NULL config pointer returns safely", true);
}

/**
 * @brief  Timer_Elapsed before, at and after the duration, and across the
 *         tick counter wrap.
 */
void Test_Timer_Elapsed(void)
{
    /* Duration has not passed */
    CHECK("not elapsed halfway",          !Timer_Elapsed(100U, 150U, 100U));
    CHECK("not elapsed 1 ms before",      !Timer_Elapsed(100U, 199U, 100U));

    /* Exactly at and after the duration */
    CHECK("elapsed exactly at duration",   Timer_Elapsed(100U, 200U, 100U));
    CHECK("elapsed after duration",        Timer_Elapsed(100U, 250U, 100U));

    /* Zero duration */
    CHECK("zero duration elapsed immediately", Timer_Elapsed(100U, 100U, 0U));

    /* Tick counter overflow */
    CHECK("elapsed across the wrap (100 of 100 ms)",
          Timer_Elapsed(UINT32_MAX - 49U, 50U, 100U));
    CHECK("not elapsed across the wrap (99 of 100 ms)",
          !Timer_Elapsed(UINT32_MAX - 49U, 49U, 100U));
}

/**
 * @brief  Timer_Remaining counts down to 0 and survives the tick wrap.
 */
void Test_Timer_Remaining(void)
{
    CHECK("full time left at the start",  Timer_Remaining(1000U, 1000U, 2000U) == 2000U);
    CHECK("half time left halfway",       Timer_Remaining(1000U, 2000U, 2000U) == 1000U);
    CHECK("0 left exactly at the end",    Timer_Remaining(1000U, 3000U, 2000U) == 0U);
    CHECK("0 left after the end",         Timer_Remaining(1000U, 9000U, 2000U) == 0U);
    CHECK("correct across the wrap (272 of 300 ms)",
          Timer_Remaining(0xFFFFFF00U, 0x10U, 300U) == 28U);
}

/* --- Delay timers ----------------------------------------------------------*/

/**
 * @brief  Start, stop and expiry requests as the logic and the clock
 *         owner see them.
 */
void Test_DelayTimer_Requests(void)
{
    DelayTimer t;

    DelayTimer_Init(&t, false);
    CHECK("starts idle",                   !t.startReq && !t.stopReq && !DelayTimer_Expired(&t));

    DelayTimer_Start(&t, 500U);
    CHECK("start asks the clock owner",    t.startReq && t.duration == 500U);
    CHECK("not expired after a start",     !DelayTimer_Expired(&t));

    DelayTimer_Expire(&t);
    CHECK("expiry is reported",            DelayTimer_Expired(&t));
    CHECK("expiry stays until restarted",  DelayTimer_Expired(&t));

    DelayTimer_Start(&t, 500U);
    CHECK("restart clears the expiry",     !DelayTimer_Expired(&t));

    DelayTimer_Expire(&t);
    DelayTimer_Stop(&t);
    CHECK("stop asks the clock owner",     t.stopReq && !t.startReq);
    CHECK("stop clears the expiry",        !DelayTimer_Expired(&t));

    DelayTimer_Start(&t, 0U);
    CHECK("zero delay expires at once",    DelayTimer_Expired(&t) && !t.startReq);

    DelayTimer_Init(&t, true);
    DelayTimer_Expire(&t);
    CHECK("periodic expiry taken once",    DelayTimer_TakeExpired(&t));
    CHECK("then cleared",                  !DelayTimer_TakeExpired(&t));
}

/**
 * @brief  A one-shot timer on the software clock expires exactly after
 *         its delay, reports the time left, and can be stopped.
 */
void Test_SoftTimer_OneShot(void)
{
    DelayTimer  t;
    DelayTimer *timers[1] = { &t };

    DelayTimer_Init(&t, false);
    DelayTimer_Start(&t, 300U);
    SoftTimer_Apply(timers, 1U, 1000U);

    CHECK("full time left after the start", SoftTimer_Left(&t, 1000U) == 300U);

    SoftTimer_Poll(timers, 1U, 1299U);
    CHECK("not expired 1 ms early",         !DelayTimer_Expired(&t));
    CHECK("1 ms left",                      SoftTimer_Left(&t, 1299U) == 1U);

    SoftTimer_Poll(timers, 1U, 1300U);
    CHECK("expired exactly on time",        DelayTimer_Expired(&t));
    CHECK("nothing left once expired",      SoftTimer_Left(&t, 1300U) == 0U);

    DelayTimer_Start(&t, 300U);
    SoftTimer_Apply(timers, 1U, 2000U);
    DelayTimer_Stop(&t);
    SoftTimer_Apply(timers, 1U, 2100U);
    SoftTimer_Poll(timers, 1U, 2400U);
    CHECK("a stopped timer never expires",  !DelayTimer_Expired(&t));

    DelayTimer_Start(&t, 100U);
    SoftTimer_Apply(timers, 1U, 0xFFFFFFC0U);
    SoftTimer_Poll(timers, 1U, 0x24U);
    CHECK("expires across the tick wrap",   DelayTimer_Expired(&t));
}

/**
 * @brief  A periodic timer on the software clock expires once per
 *         period without drifting.
 */
void Test_SoftTimer_Periodic(void)
{
    DelayTimer  t;
    DelayTimer *timers[1] = { &t };
    uint32_t    ticks = 0U;

    DelayTimer_Init(&t, true);
    DelayTimer_Start(&t, 500U);
    SoftTimer_Apply(timers, 1U, 0U);

    /* Polled every 30 ms, which does not divide the 500 ms period:
       the expiries must still be 500 ms apart on average */
    for (uint32_t now = 0U; now <= 2020U; now += 30U)
    {
        SoftTimer_Poll(timers, 1U, now);
        if (DelayTimer_TakeExpired(&t))
        {
            ticks++;
        }
    }

    CHECK("expires every period without drift (4 by 2020 ms)", ticks == 4U);
    CHECK("keeps running after expiring",         t.running);
}

/* --- Debounce --------------------------------------------------------------*/

/**
 * @brief  Debounce_Init sets every field, for both starting states.
 */
void Test_Debounce_Init(void)
{
    Debounce db = {0};

    /* Initialize with an inactive input */
    Debounce_Init(&db, false, 100U);
    CHECK("released: stable is false",    db.stable == false);
    CHECK("released: lastRaw is false",   db.lastRaw == false);
    CHECK("released: changedAt is now",   db.changedAt == 100U);
    CHECK("released: no press reported",  db.rose == false);

    /* Initialize with an active input */
    Debounce_Init(&db, true, 200U);
    CHECK("pressed: stable is true",      db.stable == true);
    CHECK("pressed: lastRaw is true",     db.lastRaw == true);
    CHECK("pressed: changedAt is now",    db.changedAt == 200U);
    CHECK("pressed: no press reported",   db.rose == false);

    /* NULL pointer handling: reaching the check is the pass */
    Debounce_Init(NULL, false, 0U);
    CHECK("NULL filter returns safely", true);
}

/**
 * @brief  Debounce_Update accepts a change only after DEBOUNCE_MS without
 *         further changes.
 */
void Test_Debounce_Update(void)
{
    Debounce db;

    Debounce_Init(&db, false, 100U);

    /* Starts in the initial state */
    CHECK("starts released",                  !Debounce_Update(&db, false, 100U));

    /* Press accepted at exactly DEBOUNCE_MS, not before */
    CHECK("press not accepted immediately",   !Debounce_Update(&db, true, 200U));
    CHECK("press not accepted 1 ms early",    !Debounce_Update(&db, true, 200U + DEBOUNCE_MS - 1U));
    CHECK("press accepted at DEBOUNCE_MS",     Debounce_Update(&db, true, 200U + DEBOUNCE_MS));
    CHECK("held button stays pressed",         Debounce_Update(&db, true, 300U));

    /* Release accepted the same way */
    CHECK("release not accepted immediately",  Debounce_Update(&db, false, 400U));
    CHECK("release accepted at DEBOUNCE_MS",  !Debounce_Update(&db, false, 400U + DEBOUNCE_MS));

    /* A glitch shorter than DEBOUNCE_MS is ignored */
    CHECK("glitch start not accepted",        !Debounce_Update(&db, true, 500U));
    CHECK("15 ms glitch not accepted",        !Debounce_Update(&db, true, 515U));
    CHECK("glitch end leaves it released",    !Debounce_Update(&db, false, 516U));

    /* Every bounce restarts the time */
    Debounce_Update(&db, true,  600U);
    Debounce_Update(&db, false, 605U);
    Debounce_Update(&db, true,  610U);
    CHECK("bounce: not accepted 15 ms after the last change", !Debounce_Update(&db, true, 625U));
    CHECK("bounce: accepted 20 ms after the last change",      Debounce_Update(&db, true, 630U));

    /* Tick counter overflow */
    Debounce_Init(&db, false, 0xFFFFFFF0U);
    Debounce_Update(&db, true, 0xFFFFFFF0U);
    CHECK("press accepted across the wrap", Debounce_Update(&db, true, 0x00000004U));

    /* NULL pointer handling */
    CHECK("NULL filter reads as released", !Debounce_Update(NULL, true, 0U));
}

/**
 * @brief  Debounce_Pressed reports each accepted press exactly once.
 */
void Test_Debounce_Pressed(void)
{
    Debounce db;

    Debounce_Init(&db, false, 0U);

    /* No button press */
    CHECK("no press at start", !Debounce_Pressed(&db));

    /* Button pressed, but not yet accepted */
    Debounce_Update(&db, true, 10U);
    CHECK("press not yet accepted", !Debounce_Pressed(&db));

    /* Button press accepted */
    Debounce_Update(&db, true, 10U + DEBOUNCE_MS);
    CHECK("press reported once accepted", Debounce_Pressed(&db));

    /* Button is still held */
    Debounce_Update(&db, true, 100U);
    CHECK("held button gives no second press", !Debounce_Pressed(&db));

    /* Button released */
    Debounce_Update(&db, false, 200U);
    Debounce_Update(&db, false, 200U + DEBOUNCE_MS);
    CHECK("release is not a press", !Debounce_Pressed(&db));

    /* A short glitch is not a press */
    Debounce_Update(&db, true,  250U);
    Debounce_Update(&db, false, 260U);
    Debounce_Update(&db, false, 290U);
    CHECK("glitch is not a press", !Debounce_Pressed(&db));

    /* Button pressed a second time */
    Debounce_Update(&db, true, 300U);
    Debounce_Update(&db, true, 300U + DEBOUNCE_MS);
    CHECK("second press reported", Debounce_Pressed(&db));

    /* NULL pointer handling */
    CHECK("NULL filter reports no press", !Debounce_Pressed(NULL));
}

/* --- Brightness and display (Task 4) ---------------------------------------*/

/**
 * @brief  Brightness_FromAdc is proportional to the potentiometer (R4.1).
 */
void Test_Brightness_FromAdc(void)
{
    CHECK("pot at 0 gives LEDs off",              Brightness_FromAdc(0U) == 0U);
    CHECK("pot at maximum gives full brightness", Brightness_FromAdc(ADC_MAX) == LED_PWM_FULL);
    CHECK("pot halfway gives half brightness",    Brightness_FromAdc(2048U) == 500U);
    CHECK("reading above maximum is clamped",     Brightness_FromAdc(5000U) == LED_PWM_FULL);
}

/**
 * @brief  Display_BarHeight shrinks in proportion to the time left (R4.2).
 */
void Test_Display_BarHeight(void)
{
    CHECK("full time gives a full bar",     Display_BarHeight(3000U, 3000U, 52U) == 52U);
    CHECK("half time gives a half bar",     Display_BarHeight(1500U, 3000U, 52U) == 26U);
    CHECK("no time left gives an empty bar", Display_BarHeight(0U, 3000U, 52U) == 0U);
    CHECK("zero total gives an empty bar",  Display_BarHeight(100U, 0U, 52U) == 0U);
    CHECK("more than total gives a full bar", Display_BarHeight(4000U, 3000U, 52U) == 52U);
}

/* --- Pedestrian crossing (Task 1) ------------------------------------------*/

/**
 * @brief  At initialization the pedestrian crossing is red and the cars
 *         green (R1.1).
 */
void Test_Pedestrian_Init(void)
{
    PedestrianCrossing ped;
    uint32_t lights;

    Pedestrian_Init(&ped, PL1_SW, 0U);
    lights = Pedestrian_GetLights(&ped);

    CHECK("pedestrian light red (R1.1)",   (lights & PL1_RED) != 0U && (lights & PL1_GREEN) == 0U);
    CHECK("car lights green (R1.1)",       (lights & (TL1_GREEN | TL3_GREEN)) == (TL1_GREEN | TL3_GREEN));
    CHECK("indicator off",                 (lights & PL1_BLUE) == 0U);
    CHECK("no request active",             !Pedestrian_IsActive(&ped));
}

/**
 * @brief  One button press runs the whole cycle with the right timing
 *         (R1.3, R1.4, R1.5, R1.6).
 *
 * The button is held from 1000 to 1100 ms; the press is accepted at
 * 1020 ms after debouncing.
 */
void Test_Pedestrian_Request(void)
{
    TimingConfig       cfg;
    PedestrianCrossing ped;
    uint32_t pressed     = 1000U + DEBOUNCE_MS;
    uint32_t carsOrange  = 0U;
    uint32_t carsRed     = 0U;
    uint32_t walkStart   = 0U;
    uint32_t walkEnd     = 0U;
    uint32_t carsGreen   = 0U;
    bool     safe        = true;

    Config_SetDefaults(&cfg);
    Pedestrian_Init(&ped, PL1_SW, 0U);

    for (uint32_t t = 0U; t < 15000U; t += CONTROL_STEP_MS)
    {
        Step_Pedestrian(&ped, &cfg, (t >= 1000U && t < 1100U), true, t);

        uint32_t lights = Pedestrian_GetLights(&ped);
        char     cars   = Colour(lights, TL1_RED, TL1_YELLOW, TL1_GREEN);
        bool     walk   = (lights & PL1_GREEN) != 0U;

        /* Record when each phase starts */
        if (carsOrange == 0U && cars == COLOUR_YELLOW)         carsOrange = t;
        if (carsRed    == 0U && cars == COLOUR_RED)            carsRed    = t;
        if (walkStart  == 0U && walk)                          walkStart  = t;
        if (walkStart  != 0U && walkEnd == 0U && !walk)        walkEnd    = t;
        if (walkEnd    != 0U && carsGreen == 0U && cars == COLOUR_GREEN) carsGreen = t;

        /* The pedestrian light is never green while cars may drive */
        if (walk && cars != COLOUR_RED)
        {
            safe = false;
        }
    }

    CHECK("cars red pedestrianDelay after the press (R1.3)",
          carsRed == pressed + cfg.pedestrianDelay);
    CHECK("cars orange for orangeDelay before red (R1.6)",
          carsRed - carsOrange == cfg.orangeDelay);
    CHECK("pedestrian green as soon as the cars are red",
          walkStart == carsRed);
    CHECK("pedestrian green for walkingDelay (R1.4)",
          walkEnd - walkStart == cfg.walkingDelay);
    CHECK("cars orange for orangeDelay before green again (R1.6)",
          carsGreen - walkEnd == cfg.orangeDelay);
    CHECK("pedestrian never green while cars are green or orange (R1.5)",
          safe);
    CHECK("request finished at the end", !Pedestrian_IsActive(&ped));
}

/**
 * @brief  The indicator toggles every toggleFreq ms until the crossing is
 *         green, then turns off (R1.2).
 */
void Test_Pedestrian_Indicator(void)
{
    TimingConfig       cfg;
    PedestrianCrossing ped;
    uint32_t pressed = 1000U + DEBOUNCE_MS;
    bool     onAtPress    = false;
    bool     offAfterOne  = true;
    bool     onAfterTwo   = false;
    bool     offWhileWalk = true;

    Config_SetDefaults(&cfg);
    Pedestrian_Init(&ped, PL1_SW, 0U);

    for (uint32_t t = 0U; t < 10000U; t += CONTROL_STEP_MS)
    {
        Step_Pedestrian(&ped, &cfg, (t >= 1000U && t < 1100U), true, t);

        uint32_t lights = Pedestrian_GetLights(&ped);
        bool     blue   = (lights & PL1_BLUE) != 0U;

        if (t == pressed)                        onAtPress   = blue;
        if (t == pressed + cfg.toggleFreq)       offAfterOne = !blue;
        if (t == pressed + 2U * cfg.toggleFreq)  onAfterTwo  = blue;
        if ((lights & PL1_GREEN) != 0U && blue)  offWhileWalk = false;
    }

    CHECK("indicator on when the press is accepted (R1.2)",    onAtPress);
    CHECK("indicator off after one toggleFreq (R1.2)",         offAfterOne);
    CHECK("indicator on again after two toggleFreq (R1.2)",    onAfterTwo);
    CHECK("indicator off while the pedestrian light is green", offWhileWalk);
}

/**
 * @brief  A press during a running cycle is ignored: one press, one walk.
 */
void Test_Pedestrian_IgnoresPressDuringCycle(void)
{
    TimingConfig       cfg;
    PedestrianCrossing ped;
    uint32_t walks    = 0U;
    bool     lastWalk = false;

    Config_SetDefaults(&cfg);
    Pedestrian_Init(&ped, PL1_SW, 0U);

    for (uint32_t t = 0U; t < 20000U; t += CONTROL_STEP_MS)
    {
        /* First press at 1000 ms, second press during the walk at 5000 ms */
        bool button = (t >= 1000U && t < 1100U) || (t >= 5000U && t < 5100U);

        Step_Pedestrian(&ped, &cfg, button, true, t);

        bool walk = Pedestrian_IsWalking(&ped);
        if (walk && !lastWalk)
        {
            walks++;
        }
        lastWalk = walk;
    }

    CHECK("press during the walk gives no second walk", walks == 1U);
}

/**
 * @brief  The walk phase waits until the crossing cars are stopped
 *         (Task 3 coordination).
 */
void Test_Pedestrian_WaitsForCars(void)
{
    TimingConfig       cfg;
    PedestrianCrossing ped;
    bool walkedEarly = false;
    bool walking     = false;

    Config_SetDefaults(&cfg);
    Pedestrian_Init(&ped, PL1_SW, 0U);

    for (uint32_t t = 0U; t < 8000U; t += CONTROL_STEP_MS)
    {
        /* Cars are only reported stopped from 6000 ms */
        bool carsStopped = (t >= 6000U);

        Step_Pedestrian(&ped, &cfg, (t >= 1000U && t < 1100U), carsStopped, t);

        if (!carsStopped && Pedestrian_IsWalking(&ped))
        {
            walkedEarly = true;
        }
        if (t == 6000U)
        {
            walking = Pedestrian_IsWalking(&ped);
        }
    }

    CHECK("no walk while the cars are not stopped",   !walkedEarly);
    CHECK("walk starts as soon as the cars are stopped", walking);

    /* NeedsStop asks the cars to stop pedestrianDelay - orangeDelay after the press */
    Pedestrian_Init(&ped, PL1_SW, 0U);
    for (uint32_t t = 0U; t <= 2020U; t += CONTROL_STEP_MS)
    {
        Step_Pedestrian(&ped, &cfg, (t >= 1000U && t < 1100U), false, t);
        if (t == 2010U)
        {
            CHECK("cars not asked to stop 10 ms early", !Pedestrian_NeedsStop(&ped));
        }
    }
    CHECK("cars asked to stop pedestrianDelay - orangeDelay after the press",
          Pedestrian_NeedsStop(&ped));
}

/**
 * @brief  A crossing set up as PL2 uses the PL2 lights and the horizontal
 *         car lights.
 */
void Test_Pedestrian_SecondCrossing(void)
{
    PedestrianCrossing ped;
    uint32_t lights;

    Pedestrian_Init(&ped, PL2_SW, 0U);
    lights = Pedestrian_GetLights(&ped);

    CHECK("PL2 pedestrian light red",       (lights & PL2_RED) != 0U);
    CHECK("horizontal car lights green",
          (lights & (TL2_GREEN | TL4_GREEN)) == (TL2_GREEN | TL4_GREEN));
    CHECK("PL1 and vertical lights untouched",
          (lights & (PL1_RED | PL1_GREEN | TL1_GREEN | TL3_GREEN)) == 0U);
    CHECK("walk lights hold only PL2 bits",
          Pedestrian_GetWalkLights(&ped) == PL2_RED);
}

/**
 * @brief  Remaining times for the display bars P and W (R4.2).
 */
void Test_Pedestrian_Remaining(void)
{
    TimingConfig       cfg;
    PedestrianCrossing ped;
    uint32_t pressed = 1000U + DEBOUNCE_MS;

    Config_SetDefaults(&cfg);
    Pedestrian_Init(&ped, PL1_SW, 0U);

    CHECK("no request: P bar empty", Pedestrian_RemainingRequest(&ped, &cfg, SoftTimer_Left, 0U) == 0U);

    for (uint32_t t = 0U; t <= pressed + cfg.pedestrianDelay + 1000U; t += CONTROL_STEP_MS)
    {
        Step_Pedestrian(&ped, &cfg, (t >= 1000U && t < 1100U), true, t);

        if (t == pressed + 500U)
        {
            CHECK("P bar counts down pedestrianDelay",
                  Pedestrian_RemainingRequest(&ped, &cfg, SoftTimer_Left, t) == cfg.pedestrianDelay - 500U);
            CHECK("W bar empty before the walk",
                  Pedestrian_RemainingWalk(&ped, SoftTimer_Left, t) == 0U);
        }
    }

    CHECK("W bar counts down walkingDelay",
          Pedestrian_RemainingWalk(&ped, SoftTimer_Left, pressed + cfg.pedestrianDelay + 1000U)
          == cfg.walkingDelay - 1000U);
}

/**
 * @brief  The pedestrian state machine driven by timer events only, as the
 *         RTOS timers drive it: each state asks for the right delay and
 *         moves on when that timer expires.
 */
void Test_Pedestrian_TimerEvents(void)
{
    TimingConfig       cfg;
    PedestrianCrossing ped;

    Config_SetDefaults(&cfg);
    Pedestrian_Init(&ped, PL1_SW, 0U);

    /* Press, accepted after the debounce time */
    Pedestrian_HandleInput(&ped, true, 0U);
    Pedestrian_HandleInput(&ped, true, DEBOUNCE_MS);
    Pedestrian_UpdateState(&ped, &cfg, DEBOUNCE_MS, true);

    CHECK("press starts the wait for pedestrianDelay - orangeDelay",
          ped.state == PED_WAITING &&
          ped.stateTimer.startReq &&
          ped.stateTimer.duration == cfg.pedestrianDelay - cfg.orangeDelay);
    CHECK("press starts the blink timer with toggleFreq",
          ped.blinkTimer.startReq && ped.blinkTimer.duration == cfg.toggleFreq);
    CHECK("cars not asked to stop before the timer expires",
          !Pedestrian_NeedsStop(&ped));

    Pedestrian_UpdateState(&ped, &cfg, 0U, true);
    CHECK("nothing happens without an expiry", ped.state == PED_WAITING);

    DelayTimer_Expire(&ped.stateTimer);
    CHECK("cars asked to stop when it expires", Pedestrian_NeedsStop(&ped));
    Pedestrian_UpdateState(&ped, &cfg, 0U, true);
    CHECK("then cars orange for orangeDelay",
          ped.state == PED_CAR_STOPPING && ped.stateTimer.duration == cfg.orangeDelay);

    DelayTimer_Expire(&ped.blinkTimer);
    Pedestrian_UpdateIndicator(&ped);
    CHECK("blink expiry toggles the indicator off", !ped.indicatorOn);

    DelayTimer_Expire(&ped.stateTimer);
    Pedestrian_UpdateState(&ped, &cfg, 0U, false);
    CHECK("no walk while the cars are not stopped", ped.state == PED_CAR_STOPPING);
    Pedestrian_UpdateState(&ped, &cfg, 0U, true);
    CHECK("walk for walkingDelay once they are",
          ped.state == PED_WALKING && ped.stateTimer.duration == cfg.walkingDelay);
    CHECK("walk stops the blink timer", ped.blinkTimer.stopReq);

    DelayTimer_Expire(&ped.stateTimer);
    Pedestrian_UpdateState(&ped, &cfg, 0U, true);
    DelayTimer_Expire(&ped.stateTimer);
    Pedestrian_UpdateState(&ped, &cfg, 0U, true);
    CHECK("orange, then idle again", ped.state == PED_IDLE && !ped.requestPending);
}

/* --- Car crossing (Task 2) -------------------------------------------------*/

/**
 * @brief  At initialization the vertical lane is green and the horizontal
 *         lane red (R2.8).
 */
void Test_CarCrossing_Init(void)
{
    TimingConfig cfg;
    CarCrossing  car;
    uint32_t     lights;

    Config_SetDefaults(&cfg);
    CarCrossing_Init(&car, &cfg, 0U);
    lights = CarCrossing_GetLights(&car);

    CHECK("vertical green (R2.8)",   Colour(lights, TL1_RED, TL1_YELLOW, TL1_GREEN) == COLOUR_GREEN &&
                                     Colour(lights, TL3_RED, TL3_YELLOW, TL3_GREEN) == COLOUR_GREEN);
    CHECK("horizontal red (R2.8)",   Colour(lights, TL2_RED, TL2_YELLOW, TL2_GREEN) == COLOUR_RED &&
                                     Colour(lights, TL4_RED, TL4_YELLOW, TL4_GREEN) == COLOUR_RED);
    CHECK("horizontal road counts as stopped", CarCrossing_IsHorizontalStopped(&car));
    CHECK("vertical road does not",           !CarCrossing_IsVerticalStopped(&car));
    CHECK("green timer requested for greenDelay",
          car.stateTimer.startReq && car.stateTimer.duration == cfg.greenDelay);
}

/**
 * @brief  With no cars, the green direction changes every greenDelay, always
 *         through orange (R2.3, R2.4).
 */
void Test_CarCrossing_NoCars(void)
{
    TimingConfig cfg;
    CarCrossing  car;
    uint32_t vOrange = 0U;
    uint32_t hOrange = 0U;
    uint32_t hGreen  = 0U;
    uint32_t hOff    = 0U;

    Config_SetDefaults(&cfg);
    CarCrossing_Init(&car, &cfg, 0U);

    for (uint32_t t = 0U; t < 20000U; t += CONTROL_STEP_MS)
    {
        Step_Car(&car, &cfg, false, false, t);

        uint32_t lights = CarCrossing_GetLights(&car);
        char     v      = Colour(lights, TL1_RED, TL1_YELLOW, TL1_GREEN);
        char     h      = Colour(lights, TL2_RED, TL2_YELLOW, TL2_GREEN);

        if (vOrange == 0U && v == COLOUR_YELLOW)                 vOrange = t;
        if (hOrange == 0U && h == COLOUR_YELLOW)                 hOrange = t;
        if (hGreen  == 0U && h == COLOUR_GREEN)                  hGreen  = t;
        if (hGreen  != 0U && hOff == 0U && h != COLOUR_GREEN)    hOff    = t;
    }

    CHECK("vertical green lasts greenDelay (R2.4)",       vOrange == cfg.greenDelay);
    CHECK("vertical orange lasts orangeDelay (R2.3)",     hOrange - vOrange == cfg.orangeDelay);
    CHECK("horizontal red to orange to green (R2.3)",     hGreen - hOrange == cfg.orangeDelay);
    CHECK("horizontal green lasts greenDelay (R2.4)",     hOff - hGreen == cfg.greenDelay);
}

/**
 * @brief  Green stays green while cars drive and nobody waits at red (R2.5).
 */
void Test_CarCrossing_StaysGreen(void)
{
    TimingConfig cfg;
    CarCrossing  car;
    bool         alwaysGreen = true;

    Config_SetDefaults(&cfg);
    CarCrossing_Init(&car, &cfg, 0U);

    for (uint32_t t = 0U; t < 30000U; t += CONTROL_STEP_MS)
    {
        Step_Car(&car, &cfg, true, false, t);

        if (Colour(CarCrossing_GetLights(&car), TL1_RED, TL1_YELLOW, TL1_GREEN) != COLOUR_GREEN)
        {
            alwaysGreen = false;
        }
    }

    CHECK("vertical stays green for 30 s with only vertical cars (R2.5)", alwaysGreen);
}

/**
 * @brief  A car at red with no cars on green gets green straight away
 *         (R2.7), going through orange (R2.3).
 */
void Test_CarCrossing_Immediate(void)
{
    TimingConfig cfg;
    CarCrossing  car;
    uint32_t arrived = 1000U + DEBOUNCE_MS;
    uint32_t vOrange = 0U;
    uint32_t hGreen  = 0U;

    Config_SetDefaults(&cfg);
    CarCrossing_Init(&car, &cfg, 0U);

    for (uint32_t t = 0U; t < 8000U; t += CONTROL_STEP_MS)
    {
        Step_Car(&car, &cfg, false, (t >= 1000U), t);

        uint32_t lights = CarCrossing_GetLights(&car);

        if (vOrange == 0U && Colour(lights, TL1_RED, TL1_YELLOW, TL1_GREEN) == COLOUR_YELLOW) vOrange = t;
        if (hGreen  == 0U && Colour(lights, TL2_RED, TL2_YELLOW, TL2_GREEN) == COLOUR_GREEN)  hGreen  = t;
    }

    CHECK("change starts when the car arrives (R2.7)",  vOrange == arrived);
    CHECK("green after the two orange phases (R2.3)",   hGreen == arrived + 2U * cfg.orangeDelay);
}

/**
 * @brief  A car at red while cars drive on green gets green redDelayMax
 *         after it arrived (R2.6).
 */
void Test_CarCrossing_MaxWait(void)
{
    TimingConfig cfg;
    CarCrossing  car;
    uint32_t arrived = 1000U + DEBOUNCE_MS;
    uint32_t hGreen  = 0U;

    Config_SetDefaults(&cfg);
    CarCrossing_Init(&car, &cfg, 0U);

    for (uint32_t t = 0U; t < 15000U; t += CONTROL_STEP_MS)
    {
        Step_Car(&car, &cfg, true, (t >= 1000U), t);

        if (hGreen == 0U &&
            Colour(CarCrossing_GetLights(&car), TL2_RED, TL2_YELLOW, TL2_GREEN) == COLOUR_GREEN)
        {
            hGreen = t;
        }
    }

    CHECK("waiting car green exactly redDelayMax after arriving (R2.6)",
          hGreen == arrived + cfg.redDelayMax);
}

/**
 * @brief  With cars coming and going on both roads for a minute, the two
 *         roads are never allowed to drive at the same time (R2.1, R2.2).
 */
void Test_CarCrossing_Safety(void)
{
    TimingConfig cfg;
    CarCrossing  car;
    bool         safe = true;

    Config_SetDefaults(&cfg);
    CarCrossing_Init(&car, &cfg, 0U);

    for (uint32_t t = 0U; t < 60000U; t += CONTROL_STEP_MS)
    {
        /* Cars arrive and leave at unrelated rates on the two roads */
        bool vertical   = ((t / 3700U) % 2U) == 1U;
        bool horizontal = ((t / 5300U) % 2U) == 1U;

        Step_Car(&car, &cfg, vertical, horizontal, t);

        uint32_t lights = CarCrossing_GetLights(&car);
        if (Colour(lights, TL1_RED, TL1_YELLOW, TL1_GREEN) != COLOUR_RED &&
            Colour(lights, TL2_RED, TL2_YELLOW, TL2_GREEN) != COLOUR_RED)
        {
            safe = false;
        }
    }

    CHECK("vertical and horizontal never both green or orange (R2.1, R2.2)", safe);
}

/**
 * @brief  Remaining times for the display bars G and R (R4.2).
 */
void Test_CarCrossing_Remaining(void)
{
    TimingConfig cfg;
    CarCrossing  car;
    uint32_t arrived = 1000U + DEBOUNCE_MS;

    Config_SetDefaults(&cfg);

    /* No cars: the vertical green counts down greenDelay */
    CarCrossing_Init(&car, &cfg, 0U);
    for (uint32_t t = 0U; t <= 1000U; t += CONTROL_STEP_MS)
    {
        Step_Car(&car, &cfg, false, false, t);
    }
    CHECK("G1 counts down greenDelay when no cars",
          CarCrossing_RemainingGreen(&car, SoftTimer_Left, 1000U, true) == cfg.greenDelay - 1000U);
    CHECK("G2 empty while horizontal is red",
          CarCrossing_RemainingGreen(&car, SoftTimer_Left, 1000U, false) == 0U);

    /* A horizontal car waits for busy vertical traffic: R2 counts down redDelayMax */
    CarCrossing_Init(&car, &cfg, 0U);
    for (uint32_t t = 0U; t <= arrived + 2000U; t += CONTROL_STEP_MS)
    {
        Step_Car(&car, &cfg, true, (t >= 1000U), t);
    }
    CHECK("R2 counts down redDelayMax while waiting",
          CarCrossing_RemainingRed(&car, &cfg, SoftTimer_Left, arrived + 2000U, false) == cfg.redDelayMax - 2000U);
    CHECK("R1 empty while vertical is green",
          CarCrossing_RemainingRed(&car, &cfg, SoftTimer_Left, arrived + 2000U, true) == 0U);
    CHECK("G1 empty while cars are driving",
          CarCrossing_RemainingGreen(&car, SoftTimer_Left, arrived + 2000U, true) == 0U);
}

/**
 * @brief  The car state machine driven by timer events only: orange phases
 *         end on expiry, and the wait timer runs only while a car waits
 *         at red for busy green traffic.
 */
void Test_CarCrossing_TimerEvents(void)
{
    TimingConfig cfg;
    CarCrossing  car;

    Config_SetDefaults(&cfg);
    CarCrossing_Init(&car, &cfg, 0U);

    /* Cars on both roads (inputs accepted after the debounce time) */
    CarCrossing_HandleInputs(&car, true, true, false, false, 0U);
    CarCrossing_HandleInputs(&car, true, true, false, false, DEBOUNCE_MS);
    CarCrossing_UpdateState(&car, &cfg, DEBOUNCE_MS);

    CHECK("both roads busy starts the wait timer (R2.6)",
          car.waitingActive && car.waitTimer.startReq &&
          car.waitTimer.duration == cfg.redDelayMax - 2U * cfg.orangeDelay);

    DelayTimer_Expire(&car.stateTimer);   /* green timer runs out: no effect with cars */
    CarCrossing_UpdateState(&car, &cfg, DEBOUNCE_MS);
    CHECK("green expiry ignored while cars drive", car.state == CAR_VERTICAL_GREEN);

    /* The waiting car leaves before its time is up */
    CarCrossing_HandleInputs(&car, true, false, false, false, 100U);
    CarCrossing_HandleInputs(&car, true, false, false, false, 100U + DEBOUNCE_MS);
    CarCrossing_UpdateState(&car, &cfg, 100U + DEBOUNCE_MS);
    CHECK("wait timer stopped when the car leaves",
          !car.waitingActive && car.waitTimer.stopReq);

    /* It comes back and waits until the timer expires */
    CarCrossing_HandleInputs(&car, true, true, false, false, 200U);
    CarCrossing_HandleInputs(&car, true, true, false, false, 200U + DEBOUNCE_MS);
    CarCrossing_UpdateState(&car, &cfg, 200U + DEBOUNCE_MS);
    DelayTimer_Expire(&car.waitTimer);
    CarCrossing_UpdateState(&car, &cfg, 200U + DEBOUNCE_MS);
    CHECK("wait expiry starts the switch with orangeDelay",
          car.state == CAR_VERTICAL_STOPPING && car.stateTimer.duration == cfg.orangeDelay);

    CarCrossing_UpdateState(&car, &cfg, 0U);
    CHECK("orange holds until its timer expires", car.state == CAR_VERTICAL_STOPPING);

    DelayTimer_Expire(&car.stateTimer);
    CarCrossing_UpdateState(&car, &cfg, 0U);
    DelayTimer_Expire(&car.stateTimer);
    CarCrossing_UpdateState(&car, &cfg, 0U);
    CHECK("two orange expiries give horizontal green with greenDelay",
          car.state == CAR_HORIZONTAL_GREEN && car.stateTimer.duration == cfg.greenDelay);
}

/* --- Complete crossing (Task 3) --------------------------------------------*/

/**
 * @brief  One minute of scripted traffic on the complete crossing, checked
 *         at every step (R1.3, R1.5, R2.2, R3.3).
 *
 * PL1 is pressed while the vertical road is green, PL2 while PL1 is still
 * being served, then cars arrive on both roads and PL2 is pressed again.
 */
void Test_Crossing_Safety(void)
{
    TimingConfig    cfg;
    TrafficCrossing x;
    CrossingInputs  in = {0};
    bool     safe     = true;
    bool     oneWalk  = true;
    bool     p1Walked = false;
    bool     p2Walked = false;
    uint32_t p1RedAt  = 0U;

    Config_SetDefaults(&cfg);
    Crossing_Init(&x, &cfg, 0U);

    for (uint32_t t = 0U; t < 60000U; t += CONTROL_STEP_MS)
    {
        in.ped[0] = (t >= 1000U && t < 1100U);
        in.ped[1] = (t >= 2000U && t < 2100U) || (t >= 30000U && t < 30100U);
        in.car[0] = (t >= 15000U && t < 40000U);
        in.car[1] = (t >= 20000U && t < 50000U);

        Step_Crossing(&x, &in, &cfg, t);

        uint32_t lights = Crossing_GetLights(&x);
        bool     vRed   = ((lights & TL1_RED) != 0U) && ((lights & TL3_RED) != 0U);
        bool     hRed   = ((lights & TL2_RED) != 0U) && ((lights & TL4_RED) != 0U);
        bool     walk1  = (lights & PL1_GREEN) != 0U;
        bool     walk2  = (lights & PL2_GREEN) != 0U;

        if ((walk1 && !vRed) || (walk2 && !hRed) || (!vRed && !hRed))
        {
            safe = false;
        }
        if (walk1 && walk2)
        {
            oneWalk = false;
        }
        p1Walked = p1Walked || walk1;
        p2Walked = p2Walked || walk2;
        if (p1RedAt == 0U && t > 1000U && vRed)
        {
            p1RedAt = t;
        }
    }

    CHECK("pedestrian green only on a red road, roads never both moving (R1.5, R2.2)", safe);
    CHECK("only one pedestrian crossing green at a time (R3.3)", oneWalk);
    CHECK("PL1 request is served", p1Walked);
    CHECK("PL2 requests are served", p2Walked);
    CHECK("vertical road red pedestrianDelay after the PL1 press (R1.3)",
          p1RedAt == 1000U + DEBOUNCE_MS + cfg.pedestrianDelay);
}

/**
 * @brief  Crossing_GetRemaining fills the eight display bars in the order
 *         P1 W1 P2 W2 G1 R1 G2 R2 (R4.2).
 */
void Test_Crossing_Remaining(void)
{
    TimingConfig    cfg;
    TrafficCrossing x;
    CrossingInputs  in = {0};
    uint32_t        remaining[8];
    uint32_t        pressed = 1000U + DEBOUNCE_MS;

    Config_SetDefaults(&cfg);
    Crossing_Init(&x, &cfg, 0U);

    for (uint32_t t = 0U; t <= pressed + 500U; t += CONTROL_STEP_MS)
    {
        in.ped[0] = (t >= 1000U && t < 1100U);
        Step_Crossing(&x, &in, &cfg, t);
    }
    Crossing_GetRemaining(&x, &cfg, SoftTimer_Left, pressed + 500U, remaining);

    CHECK("P1 counts down after the PL1 press", remaining[0] == cfg.pedestrianDelay - 500U);
    CHECK("W1 empty before the walk",           remaining[1] == 0U);
    CHECK("P2 and W2 empty without a PL2 press", remaining[2] == 0U && remaining[3] == 0U);
    CHECK("G1 counts down while vertical is idle green",
          remaining[4] == cfg.greenDelay - (pressed + 500U));
    CHECK("R1, G2 and R2 empty", remaining[5] == 0U && remaining[6] == 0U && remaining[7] == 0U);
}

/**
 * @brief  Crossing_GetTimers lists every timer of the crossing in the
 *         TMR_ order, and only the blink timers are periodic.
 */
void Test_Crossing_Timers(void)
{
    TimingConfig    cfg;
    TrafficCrossing x;
    DelayTimer     *timers[TMR_COUNT];
    uint32_t        total[8];

    Config_SetDefaults(&cfg);
    Crossing_Init(&x, &cfg, 0U);
    Crossing_GetTimers(&x, timers);

    CHECK("road timers first",  timers[TMR_ROAD_STATE] == &x.road.stateTimer &&
                                timers[TMR_ROAD_WAIT]  == &x.road.waitTimer);
    CHECK("then PL1",           timers[TMR_PL1_STATE] == &x.ped[0].stateTimer &&
                                timers[TMR_PL1_BLINK] == &x.ped[0].blinkTimer);
    CHECK("then PL2",           timers[TMR_PL2_STATE] == &x.ped[1].stateTimer &&
                                timers[TMR_PL2_BLINK] == &x.ped[1].blinkTimer);
    CHECK("only blink timers are periodic",
          timers[TMR_PL1_BLINK]->periodic && timers[TMR_PL2_BLINK]->periodic &&
          !timers[TMR_ROAD_STATE]->periodic && !timers[TMR_ROAD_WAIT]->periodic &&
          !timers[TMR_PL1_STATE]->periodic && !timers[TMR_PL2_STATE]->periodic);

    Crossing_GetBarTotals(&cfg, total);
    CHECK("bar totals in display order",
          total[0] == cfg.pedestrianDelay && total[1] == cfg.walkingDelay &&
          total[4] == cfg.greenDelay && total[7] == cfg.redDelayMax);
}

/* Private functions ---------------------------------------------------------*/

/**
 * @brief  True if a timing value is non-zero and fits in 16 bits.
 *
 * @param  value  Timing value in ms.
 * @return true if the value is in the range 1 to MAX_CONFIG_VALUE_MS.
 */
static bool ValueInRange(uint32_t value)
{
    return (value > 0U) && (value <= MAX_CONFIG_VALUE_MS);
}

/**
 * @brief  Colour shown by one traffic light in an LED pattern.
 *
 * @param  lights  LED pattern.
 * @param  red     Mask of the light's red LED.
 * @param  yellow  Mask of the light's yellow LED.
 * @param  green   Mask of the light's green LED.
 * @return COLOUR_GREEN, COLOUR_YELLOW, COLOUR_RED or COLOUR_OFF.
 */
static char Colour(uint32_t lights, uint32_t red, uint32_t yellow, uint32_t green)
{
    if ((lights & green) != 0U)
    {
        return COLOUR_GREEN;
    }
    if ((lights & yellow) != 0U)
    {
        return COLOUR_YELLOW;
    }
    if ((lights & red) != 0U)
    {
        return COLOUR_RED;
    }
    return COLOUR_OFF;
}

/**
 * @brief  One control step of a pedestrian crossing, as in the Task 1 loop.
 *
 * @param  ped          Pedestrian crossing to step.
 * @param  cfg          Timing configuration.
 * @param  button       Raw state of the pedestrian button (true = pressed).
 * @param  carsStopped  The crossed road is red.
 * @param  now          Simulated time in ms.
 */
static void Step_Pedestrian(PedestrianCrossing *ped, const TimingConfig *cfg,
                            bool button, bool carsStopped, uint32_t now)
{
    DelayTimer *timers[2];

    Pedestrian_GetTimers(ped, timers);
    SoftTimer_Poll(timers, 2U, now);

    Pedestrian_HandleInput(ped, button, now);
    Pedestrian_UpdateState(ped, cfg, now, carsStopped);
    Pedestrian_UpdateIndicator(ped);

    SoftTimer_Apply(timers, 2U, now);
}

/**
 * @brief  One control step of the car crossing, as in the Task 2 loop.
 *
 * @param  car         Car crossing to step.
 * @param  cfg         Timing configuration.
 * @param  vertical    A car is present at TL1 (vertical road).
 * @param  horizontal  A car is present at TL2 (horizontal road).
 * @param  now         Simulated time in ms.
 */
static void Step_Car(CarCrossing *car, const TimingConfig *cfg,
                     bool vertical, bool horizontal, uint32_t now)
{
    DelayTimer *timers[2];

    CarCrossing_GetTimers(car, timers);
    SoftTimer_Poll(timers, 2U, now);

    CarCrossing_HandleInputs(car, vertical, horizontal, false, false, now);
    CarCrossing_UpdateState(car, cfg, now);

    SoftTimer_Apply(timers, 2U, now);
}

/**
 * @brief  One control step of the complete crossing, as in the Task 3 loop.
 *
 * @param  x    Complete crossing to step.
 * @param  in   Raw inputs of the car switches and pedestrian buttons.
 * @param  cfg  Timing configuration.
 * @param  now  Simulated time in ms.
 */
static void Step_Crossing(TrafficCrossing *x, const CrossingInputs *in,
                          const TimingConfig *cfg, uint32_t now)
{
    DelayTimer *timers[TMR_COUNT];

    Crossing_GetTimers(x, timers);
    SoftTimer_Poll(timers, TMR_COUNT, now);

    Crossing_Update(x, in, cfg, now);

    SoftTimer_Apply(timers, TMR_COUNT, now);
}
