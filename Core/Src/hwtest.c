/**
 * @file    hwtest.c
 * @brief   Manual hardware tests for the shift registers and the inputs.
 *
 * These tests are checked by eye on the board, so (except Test_SR_Init)
 * each one runs forever. Call one at a time, e.g. from main() instead of
 * traffic_crossing_program().
 *
 * @author  Bryan, Josef
 * @date    2026-12-07
 */

/* Includes ------------------------------------------------------------------*/
#include "hwtest.h"
#include "hardware.h"
#include "main.h"

/* Private defines -----------------------------------------------------------*/
#define LD2_PORT  GPIOA        /**< Port of the Nucleo user LED LD2. */
#define LD2_PIN   GPIO_PIN_5   /**< Pin of the Nucleo user LED LD2. */

/* Public functions ----------------------------------------------------------*/

/**
 * @brief  SR_Init leaves reset inactive and the latch low.
 *
 * Stops in Error_Handler() on a failure; lights LD2 on the Nucleo if all
 * checks pass. (OE# is now driven by the TIM3 PWM, so it is not read here.)
 */
void Test_SR_Init(void)
{
    SR_Init();

    /* Reset is inactive */
    if (HAL_GPIO_ReadPin(_595_Reset_GPIO_Port, _595_Reset_Pin) != GPIO_PIN_SET)
        Error_Handler();

    /* Latch is low */
    if (HAL_GPIO_ReadPin(_595_STCP_GPIO_Port, _595_STCP_Pin) != GPIO_PIN_RESET)
        Error_Handler();

    HAL_GPIO_WritePin(LD2_PORT, LD2_PIN, GPIO_PIN_SET);
}

/**
 * @brief  All 24 outputs on for 1 s, then all off for 1 s, forever.
 */
void Test_SR_Write(void)
{
    while (1)
    {
        SR_Write(0xFFFFFF);  /* all outputs on */
        HAL_Delay(1000);

        SR_Write(0x000000);  /* all outputs off */
        HAL_Delay(1000);
    }
}

/**
 * @brief  One red light at a time, TL1 to TL4, to check the byte order.
 */
void Test_SR_Bits(void)
{
    while (1)
    {
        SR_Write(TL1_RED);
        HAL_Delay(2000);

        SR_Write(TL2_RED);
        HAL_Delay(2000);

        SR_Write(TL3_RED);
        HAL_Delay(2000);

        SR_Write(TL4_RED);
        HAL_Delay(2000);

        SR_Write(0);
        HAL_Delay(2000);
    }
}

/**
 * @brief  Steps through the Task 1 light combinations on TL1 and PL1.
 */
void Test_SR_LEDs(void)
{
    while (1)
    {
        SR_Write(TL1_GREEN | PL1_RED);
        HAL_Delay(2000);

        SR_Write(TL1_YELLOW | PL1_RED);
        HAL_Delay(2000);

        SR_Write(TL1_RED | PL1_GREEN);
        HAL_Delay(2000);

        SR_Write(0);
        HAL_Delay(2000);
    }
}

/**
 * @brief  Lights a crossing's blue indicator while its button is held.
 */
void Test_Read_Pedestrian(void)
{
    while (1)
    {
        uint32_t lights = 0;

        if (Inputs_ReadPed(PL1_SW))
            lights |= PL1_BLUE;

        if (Inputs_ReadPed(PL2_SW))
            lights |= PL2_BLUE;

        SR_Write(lights);
        HAL_Delay(10);
    }
}

/**
 * @brief  Lights a traffic light's green while its car switch is on.
 */
void Test_Read_Car(void)
{
    while (1)
    {
        uint32_t lights = 0;

        if (Inputs_ReadCar(TL1_CAR))
            lights |= TL1_GREEN;

        if (Inputs_ReadCar(TL2_CAR))
            lights |= TL2_GREEN;

        if (Inputs_ReadCar(TL3_CAR))
            lights |= TL3_GREEN;

        if (Inputs_ReadCar(TL4_CAR))
            lights |= TL4_GREEN;

        SR_Write(lights);
        HAL_Delay(10);
    }
}

/**
 * @brief  Flashes a crossing's blue indicator for 200 ms on each debounced
 *         button press, to check that one press counts once.
 */
void Test_DebounceButtons(void)
{
    Debounce ped1;
    Debounce ped2;

    uint32_t now    = HAL_GetTick();
    uint32_t start1 = 0;
    uint32_t start2 = 0;
    uint32_t lights = 0;

    Debounce_Init(&ped1, Inputs_ReadPed(PL1_SW), now);
    Debounce_Init(&ped2, Inputs_ReadPed(PL2_SW), now);

    while (1)
    {
        now = HAL_GetTick();

        Debounce_Update(&ped1, Inputs_ReadPed(PL1_SW), now);
        Debounce_Update(&ped2, Inputs_ReadPed(PL2_SW), now);

        if (Debounce_Pressed(&ped1))
        {
            lights |= PL1_BLUE;
            start1 = now;
        }

        if (Debounce_Pressed(&ped2))
        {
            lights |= PL2_BLUE;
            start2 = now;
        }

        /* Turn the indicators off again after 200 ms */
        if (Timer_Elapsed(start1, now, 200U))
        {
            lights &= ~PL1_BLUE;
        }

        if (Timer_Elapsed(start2, now, 200U))
        {
            lights &= ~PL2_BLUE;
        }

        SR_Write(lights);
        HAL_Delay(1);
    }
}
