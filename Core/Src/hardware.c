/**
 * @file    hardware.c
 * @brief   Hardware interface for the traffic light shield: timing
 *          defaults, shift register output and input reading.
 * @author  Bryan, Josef
 * @date    2026-12-04
 */

/* Includes ------------------------------------------------------------------*/
#include <stddef.h>
#include "hardware.h"
#include "main.h"
#include "spi.h"
#include "adc.h"
#include "tim.h"

/* Private defines -----------------------------------------------------------*/

/** @name Default timing values in ms
 *  @{
 */
#define DEFAULT_TOGGLE_FREQ_MS       500U    /**< toggleFreq: toggle period of the pedestrian indicator. */
#define DEFAULT_PEDESTRIAN_DELAY_MS  3000U   /**< pedestrianDelay: button press until the car signals are red. */
#define DEFAULT_WALKING_DELAY_MS     5000U   /**< walkingDelay: time the pedestrian signal is green. */
#define DEFAULT_ORANGE_DELAY_MS      2000U   /**< orangeDelay: time a car signal is orange. */
#define DEFAULT_GREEN_DELAY_MS       6000U   /**< greenDelay: green time when no cars are active. */
#define DEFAULT_RED_DELAY_MAX_MS     10000U  /**< redDelayMax: longest wait at red while other cars drive. */
/** @} */

/** Longest time an SPI transfer to the shift registers may take, in ms. */
#define SR_SPI_TIMEOUT_MS  100U

/** Longest time an ADC conversion of the potentiometer may take, in ms. */
#define POT_TIMEOUT_MS     10U

/* Private variables ---------------------------------------------------------*/

/* Public functions ----------------------------------------------------------*/

/**
 * @brief  Fill a timing configuration with the default values.
 *
 * Sets every timing value used by the state machines from the DEFAULT_*
 * constants in this file. Call it once at start-up.
 *
 * @param[out] cfg  Configuration to fill. Nothing happens if NULL.
 */
void Config_SetDefaults(TimingConfig *cfg)
{
    if (cfg == NULL) {
        return;
    }

    cfg->toggleFreq      = DEFAULT_TOGGLE_FREQ_MS;
    cfg->pedestrianDelay = DEFAULT_PEDESTRIAN_DELAY_MS;
    cfg->walkingDelay    = DEFAULT_WALKING_DELAY_MS;
    cfg->orangeDelay     = DEFAULT_ORANGE_DELAY_MS;
    cfg->greenDelay      = DEFAULT_GREEN_DELAY_MS;
    cfg->redDelayMax     = DEFAULT_RED_DELAY_MAX_MS;
}

/**
 * @brief  Check whether a time interval has passed.
 *
 * Uses unsigned subtraction, so the result stays correct when the
 * millisecond tick counter wraps around after about 49.7 days.
 * Pure logic: the caller supplies the current time, so the function
 * can be tested without the hardware.
 *
 * @param  start     Tick value when the interval began, in ms.
 * @param  now       Current tick value, in ms (e.g. from HAL_GetTick()).
 * @param  duration  Length of the interval, in ms.
 * @retval true   At least @p duration ms have passed since @p start.
 * @retval false  The interval has not passed yet.
 */
bool Timer_Elapsed(uint32_t start, uint32_t now, uint32_t duration)
{
    return (now - start) >= duration;
}

/**
 * @brief  Time left of an interval.
 *
 * Wrap-safe like Timer_Elapsed(). Used for the Task 4 display bars.
 *
 * @param  start     Tick value when the interval began, in ms.
 * @param  now       Current tick value, in ms.
 * @param  duration  Length of the interval, in ms.
 * @return Milliseconds left, or 0 once the interval has passed.
 */
uint32_t Timer_Remaining(uint32_t start, uint32_t now, uint32_t duration)
{
    uint32_t elapsed = now - start;

    return (elapsed >= duration) ? 0U : (duration - elapsed);
}

/**
 * @brief  Set a debounce filter to a known state.
 *
 * @param[out] db       Filter to initialise. Nothing happens if NULL.
 * @param      initial  Starting state, normally the first raw reading.
 * @param      now      Current tick, in ms.
 */
void Debounce_Init(Debounce *db, bool initial, uint32_t now)
{
    if (db == NULL) {
        return;
    }

    db->stable    = initial;
    db->lastRaw   = initial;
    db->changedAt = now;
    db->rose      = false;
}

/**
 * @brief  Feed a new raw reading into a debounce filter.
 *
 * The stable state changes only after the raw reading has stayed the
 * same for DEBOUNCE_MS. Any change in the raw reading restarts that time.
 * Call it regularly (every 10 ms or faster) for each input.
 *
 * @param[in,out] db   Filter to update. Returns false if NULL.
 * @param         raw  Current raw reading, true = active.
 * @param         now  Current tick, in ms.
 * @return The debounced state after this update.
 */
bool Debounce_Update(Debounce *db, bool raw, uint32_t now)
{
    if (db == NULL) {
        return false;
    }

    db->rose = false;

    if (raw != db->lastRaw) {
        db->lastRaw   = raw;
        db->changedAt = now;
    }

    if ((raw != db->stable) && Timer_Elapsed(db->changedAt, now, DEBOUNCE_MS)) {
        db->stable = raw;
        db->rose   = raw;
    }

    return db->stable;
}

/**
 * @brief  Check whether the last update registered a new press.
 *
 * True only in the single update where the stable state went from
 * false to true, so a held button counts as one press.
 *
 * @param[in] db  Filter to check.
 * @retval true   A new press was accepted in the last update.
 * @retval false  No new press, or @p db is NULL.
 */
bool Debounce_Pressed(const Debounce *db)
{
    return (db != NULL) && db->rose;
}

/**
 * @brief  Put the shift registers in a known state with all LEDs off.
 *
 * Starts the brightness PWM on OE# with the LEDs off, clears the shift
 * registers with a reset pulse, latches the cleared data to the outputs,
 * then sets full brightness. Call once at start-up, after the MX_..._Init()
 * functions.
 */
void SR_Init(void)
{
    /* OE# is driven by TIM3 PWM: start it with the LEDs off */
    LED_SetBrightness(0U);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);

    /* Latch starts low, so the next rising edge copies data to the outputs */
    HAL_GPIO_WritePin(_595_STCP_GPIO_Port, _595_STCP_Pin, GPIO_PIN_RESET);

    /* Pulse MR# low to clear all three shift registers */
    HAL_GPIO_WritePin(_595_Reset_GPIO_Port, _595_Reset_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(_595_Reset_GPIO_Port, _595_Reset_Pin, GPIO_PIN_SET);

    /* Copy the cleared shift registers to the outputs */
    HAL_GPIO_WritePin(_595_STCP_GPIO_Port, _595_STCP_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(_595_STCP_GPIO_Port, _595_STCP_Pin, GPIO_PIN_RESET);

    /* Turn the outputs on at full brightness */
    LED_SetBrightness(LED_PWM_FULL);
}

/**
 * @brief  Show a 24-bit pattern on the traffic light LEDs.
 *
 * Sends three bytes over SPI3, highest byte first: the first byte is
 * shifted through to U3 and the last one stays in U1. Then pulses
 * STCP so all 24 outputs change at the same moment.
 *
 * @param  data  LED pattern built from the TLx_ and PLx_ masks.
 *               Bits 24-31 are ignored.
 */
void SR_Write(uint32_t data)
{
    uint8_t bytes[3];

    bytes[0] = (uint8_t)((data >> 16) & 0xFFU);  /* U3: TL3, TL4 */
    bytes[1] = (uint8_t)((data >> 8)  & 0xFFU);  /* U2: TL2, PL2 */
    bytes[2] = (uint8_t)(data & 0xFFU);          /* U1: TL1, PL1 */

    if (HAL_SPI_Transmit(&hspi3, bytes, sizeof(bytes), SR_SPI_TIMEOUT_MS) != HAL_OK) {
        Error_Handler();
    }

    /* Rising edge on STCP copies the shifted bits to the outputs */
    HAL_GPIO_WritePin(_595_STCP_GPIO_Port, _595_STCP_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(_595_STCP_GPIO_Port, _595_STCP_Pin, GPIO_PIN_RESET);
}

/**
 * @brief  Read a car switch.
 *
 * @param  lane  TL1_CAR to TL4_CAR.
 * @retval true   A car is present (switch reads high).
 * @retval false  No car, or @p lane is not a valid lane.
 */
bool Inputs_ReadCar(uint8_t lane)
{
    switch (lane) {
    	case TL1_CAR:
    		return HAL_GPIO_ReadPin(TL1_Car_GPIO_Port, TL1_Car_Pin) == GPIO_PIN_SET;
    	case TL2_CAR:
    		return HAL_GPIO_ReadPin(TL2_Car_GPIO_Port, TL2_Car_Pin) == GPIO_PIN_SET;
    	case TL3_CAR:
    		return HAL_GPIO_ReadPin(TL3_Car_GPIO_Port, TL3_Car_Pin) == GPIO_PIN_SET;
    	case TL4_CAR:
    		return HAL_GPIO_ReadPin(TL4_Car_GPIO_Port, TL4_Car_Pin) == GPIO_PIN_SET;
    	default:
    		return false;
    }
}

/**
 * @brief  Read a pedestrian button.
 *
 * The buttons pull the pin to GND when pressed (active low), so a low
 * reading is returned as true.
 *
 * @param  crossing  PL1_SW or PL2_SW.
 * @retval true   The button is pressed.
 * @retval false  Not pressed, or @p crossing is not a valid crossing.
 */
bool Inputs_ReadPed(uint8_t crossing)
{
    switch (crossing) {
    	case PL1_SW:
    		return HAL_GPIO_ReadPin(PL1_Switch_GPIO_Port, PL1_Switch_Pin) == GPIO_PIN_RESET;
    	case PL2_SW:
    		return HAL_GPIO_ReadPin(PL2_Switch_GPIO_Port, PL2_Switch_Pin) == GPIO_PIN_RESET;
    	default:
    		return false;
    }
}

/**
 * @brief  Calibrate the ADC used for the potentiometer.
 *
 * Call once at start-up, after MX_ADC1_Init().
 */
void Pot_Init(void)
{
    HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED);
}

/**
 * @brief  Read the potentiometer.
 *
 * @return ADC reading, 0 (one end) to ADC_MAX (other end).
 */
uint32_t Pot_Read(void)
{
    uint32_t value;

    HAL_ADC_Start(&hadc1);
    HAL_ADC_PollForConversion(&hadc1, POT_TIMEOUT_MS);
    value = HAL_ADC_GetValue(&hadc1);
    HAL_ADC_Stop(&hadc1);

    return value;
}

/**
 * @brief  Convert a potentiometer reading to a PWM compare value.
 *
 * Pure logic, proportional (R4.1): 0 gives LEDs off, ADC_MAX gives
 * full brightness.
 *
 * @param  adc  ADC reading, 0..ADC_MAX.
 * @return Compare value, 0..LED_PWM_FULL.
 */
uint32_t Brightness_FromAdc(uint32_t adc)
{
    if (adc >= ADC_MAX) {
        return LED_PWM_FULL;
    }
    return (adc * LED_PWM_FULL) / ADC_MAX;
}

/**
 * @brief  Set the brightness of all shift register LEDs.
 *
 * TIM3 channel 2 drives OE# with low polarity, so the LEDs are on for
 * @p compare out of every LED_PWM_FULL counts.
 *
 * @param  compare  0 (off) to LED_PWM_FULL (full brightness).
 */
void LED_SetBrightness(uint32_t compare)
{
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, compare);
}

/* Private functions ---------------------------------------------------------*/
