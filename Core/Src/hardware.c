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

/* Private defines -----------------------------------------------------------*/

/**
 * @name Default timing values in ms (placeholders until agreed)
 * @{
 */

#define DEFAULT_TOGGLE_FREQ_MS        500U
#define DEFAULT_PEDESTRIAN_DELAY_MS   3000U
#define DEFAULT_WALKING_DELAY_MS      5000U
#define DEFAULT_ORANGE_DELAY_MS       2000U
#define DEFAULT_GREEN_DELAY_MS        6000U
#define DEFAULT_RED_DELAY_MAX_MS      10000U

/** @} */

/** Longest time an SPI transfer to the shift registers may take, in ms. */
#define SR_SPI_TIMEOUT_MS             100U

/* Private variables ---------------------------------------------------------*/


/* Public functions ----------------------------------------------------------*/

/**
 * @brief Fill a timing configuration with the default values.
 *
 * Sets every timing value used by the Task 1 and Task 2 state machines
 * from the DEFAULT_* constants in this file. Call it once at start-up;
 * Task 5 can change individual values afterwards.
 *
 * @param[out] cfg Configuration to fill. Nothing happens if NULL.
 */
void Config_SetDefaults(TimingConfig *cfg)
{
    if (cfg == NULL)
    {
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
 * @brief Check whether a time interval has passed.
 *
 * Uses unsigned subtraction, so the result stays correct when the
 * millisecond tick counter wraps around after about 49.7 days.
 * Pure logic: the caller supplies the current time, so the function
 * can be tested without the hardware.
 *
 * @param start     Tick value when the interval began, in ms.
 * @param now       Current tick value, in ms (e.g. from HAL_GetTick()).
 * @param duration  Length of the interval, in ms.
 *
 * @retval true     At least @p duration ms have passed since @p start.
 * @retval false    The interval has not passed yet.
 */
bool Timer_Elapsed(uint32_t start, uint32_t now, uint32_t duration)
{
    return (now - start) >= duration;
}

/**
 * @brief Set a debounce filter to a known state.
 *
 * @param[out] db       Filter to initialise. Nothing happens if NULL.
 * @param      initial  Starting state, normally the first raw reading.
 * @param      now      Current tick, in ms.
 */
void Debounce_Init(Debounce *db, bool initial, uint32_t now)
{
    if (db == NULL)
    {
        return;
    }

    db->stable    = initial;
    db->lastRaw   = initial;
    db->changedAt = now;
    db->rose      = false;
}

/**
 * @brief Feed a new raw reading into a debounce filter.
 *
 * The stable state changes only after the raw reading has stayed the
 * same for DEBOUNCE_MS. Any change in the raw reading restarts that time.
 * Call it regularly (every 10 ms or faster) for each input.
 *
 * @param[in,out] db   Filter to update. Returns false if NULL.
 * @param         raw  Current raw reading, true = active.
 * @param         now  Current tick, in ms.
 *
 * @return The debounced state after this update.
 */
bool Debounce_Update(Debounce *db, bool raw, uint32_t now)
{
    if (db == NULL)
    {
        return false;
    }

    db->rose = false;

    if (raw != db->lastRaw)
    {
        db->lastRaw   = raw;
        db->changedAt = now;
    }

    if ((raw != db->stable) &&
        Timer_Elapsed(db->changedAt, now, DEBOUNCE_MS))
    {
        db->stable = raw;
        db->rose   = raw;
    }

    return db->stable;
}

/**
 * @brief Check whether the last update registered a new press.
 *
 * True only in the single update where the stable state went from
 * false to true, so a held button counts as one press.
 *
 * @param[in] db Filter to check.
 *
 * @retval true  A new press was accepted in the last update.
 * @retval false No new press, or @p db is NULL.
 */
bool Debounce_Pressed(const Debounce *db)
{
    return (db != NULL) && db->rose;
}

/**
 * @brief Put the shift registers in a known state with all LEDs off.
 *
 * Disables the outputs, clears the shift registers with a reset pulse,
 * latches the cleared data to the outputs, then enables them again.
 * Call once at start-up, after MX_GPIO_Init() and MX_SPI3_Init().
 */
void SR_Init(void)
{
    /* Disable the outputs while initialising (OE# is active low) */
    HAL_GPIO_WritePin(Enable_595_GPIO_Port, Enable_595_Pin, GPIO_PIN_SET);

    /* Latch starts low, so the next rising edge copies data to the outputs */
    HAL_GPIO_WritePin(STCP_595_GPIO_Port, STCP_595_Pin, GPIO_PIN_RESET);

    /* Pulse MR# low to clear all three shift registers */
    HAL_GPIO_WritePin(Reset_595_GPIO_Port, Reset_595_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(Reset_595_GPIO_Port, Reset_595_Pin, GPIO_PIN_SET);

    /* Copy the cleared shift registers to the outputs */
    HAL_GPIO_WritePin(STCP_595_GPIO_Port, STCP_595_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(STCP_595_GPIO_Port, STCP_595_Pin, GPIO_PIN_RESET);

    /* Enable the outputs again */
    HAL_GPIO_WritePin(Enable_595_GPIO_Port, Enable_595_Pin, GPIO_PIN_RESET);
}

/**
 * @brief Show a 24-bit pattern on the traffic light LEDs.
 *
 * Sends three bytes over SPI3, highest byte first: the first byte is
 * shifted through to U3 and the last one stays in U1. Then pulses
 * STCP so all 24 outputs change at the same moment.
 *
 * @param data LED pattern built from the TLx_ and PLx_ masks.
 *             Bits 24-31 are ignored.
 */
void SR_Write(uint32_t data)
{
    uint8_t bytes[3];

    bytes[0] = (uint8_t)((data >> 16) & 0xFFU);  /* U3: TL3, TL4 */
    bytes[1] = (uint8_t)((data >> 8)  & 0xFFU);  /* U2: TL2, PL2 */
    bytes[2] = (uint8_t)(data & 0xFFU);          /* U1: TL1, PL1 */

    if (HAL_SPI_Transmit(&hspi3, bytes, sizeof(bytes),
                         SR_SPI_TIMEOUT_MS) != HAL_OK)
    {
        Error_Handler();
    }

    /* Rising edge on STCP copies the shifted bits to the outputs */
    HAL_GPIO_WritePin(STCP_595_GPIO_Port, STCP_595_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(STCP_595_GPIO_Port, STCP_595_Pin, GPIO_PIN_RESET);
}

/**
 * @brief Read a car switch.
 *
 * @param lane TL1_CAR to TL4_CAR.
 *
 * @retval true  A car is present (switch reads high).
 * @retval false No car, or @p lane is not a valid lane.
 */
bool Inputs_ReadCar(uint8_t lane)
{
    switch (lane)
    {
        case TL1_CAR:
            return HAL_GPIO_ReadPin(TL1_Car_GPIO_Port,
                                   TL1_Car_Pin) == GPIO_PIN_SET;

        case TL2_CAR:
            return HAL_GPIO_ReadPin(TL2_Car_GPIO_Port,
                                   TL2_Car_Pin) == GPIO_PIN_SET;

        case TL3_CAR:
            return HAL_GPIO_ReadPin(TL3_Car_GPIO_Port,
                                   TL3_Car_Pin) == GPIO_PIN_SET;

        case TL4_CAR:
            return HAL_GPIO_ReadPin(TL4_Car_GPIO_Port,
                                   TL4_Car_Pin) == GPIO_PIN_SET;

        default:
            return false;
    }
}

/**
 * @brief Read a pedestrian button.
 *
 * The buttons pull the pin to GND when pressed (active low), so a low
 * reading is returned as true.
 *
 * @param crossing PL1_SW or PL2_SW.
 *
 * @retval true  The button is pressed.
 * @retval false Not pressed, or @p crossing is not a valid crossing.
 */
bool Inputs_ReadPed(uint8_t crossing)
{
    switch (crossing)
    {
        case PL1_SW:
            return HAL_GPIO_ReadPin(PL1_Switch_GPIO_Port,
                                   PL1_Switch_Pin) == GPIO_PIN_RESET;

        case PL2_SW:
            return HAL_GPIO_ReadPin(PL2_Switch_GPIO_Port,
                                   PL2_Switch_Pin) == GPIO_PIN_RESET;

        default:
            return false;
    }
}

/* Private functions ---------------------------------------------------------*/
