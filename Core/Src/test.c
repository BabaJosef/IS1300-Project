/*
 * test.c
 *
 *  Created on: Dec 2, 2026
 *      Author: Josef Shahho
 */

#include <stddef.h>
#include "test.h"
#include "hardware.h"
#include "main.h"
#include "pedestrian.h"


void test_program(void)
{

}



void Test_SR_Init(void)
{
    SR_Init();

    // Check that reset is inactive
    if (HAL_GPIO_ReadPin(Reset_595_GPIO_Port, Reset_595_Pin) != GPIO_PIN_SET)
        Error_Handler();

    // Check that outputs are enabled
    if (HAL_GPIO_ReadPin(Enable_595_GPIO_Port, Enable_595_Pin) != GPIO_PIN_RESET)
        Error_Handler();

    // Check that latch is LOW
    if (HAL_GPIO_ReadPin(STCP_595_GPIO_Port, STCP_595_Pin) != GPIO_PIN_RESET)
        Error_Handler();

    // Turn on the Nucleo LED if all checks pass
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);
}

void Test_SR_Write(void)
{
    while (1)
    {
        SR_Write(0xFFFFFF); // All output bits ON
        HAL_Delay(1000);

        SR_Write(0x000000); // All output bits OFF
        HAL_Delay(1000);
    }
}

void Test_SR_Bits(void)
{
    while (1)
    {
        SR_Write(1UL << 0);  // TL1 Red
        HAL_Delay(2000);

        SR_Write(1UL << 8);  // TL2 Red
        HAL_Delay(2000);

        SR_Write(1UL << 16); // TL3 Red
        HAL_Delay(2000);

        SR_Write(1UL << 19); // TL4 Red
        HAL_Delay(2000);

        SR_Write(0);
        HAL_Delay(2000);
    }
}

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

void Test_Config_SetDefaults(void)
{
    TimingConfig cfg = {0};

    Config_SetDefaults(&cfg);

    if (cfg.toggleFreq != 500U)
        Error_Handler();

    if (cfg.pedestrianDelay != 3000U)
        Error_Handler();

    if (cfg.walkingDelay != 5000U)
        Error_Handler();

    if (cfg.orangeDelay != 2000U)
        Error_Handler();

    if (cfg.greenDelay != 6000U)
        Error_Handler();

    if (cfg.redDelayMax != 10000U)
        Error_Handler();

    /* Test NULL pointer handling */
    Config_SetDefaults(NULL);
}

void Test_Timer_Elapsed(void)
{
    /* Duration has not passed */
    if (Timer_Elapsed(100U, 150U, 100U))
        Error_Handler();

    /* Exactly at the duration */
    if (!Timer_Elapsed(100U, 200U, 100U))
        Error_Handler();

    /* Duration has passed */
    if (!Timer_Elapsed(100U, 250U, 100U))
        Error_Handler();

    /* Zero duration */
    if (!Timer_Elapsed(100U, 100U, 0U))
        Error_Handler();

    /* Tick counter overflow */
    if (!Timer_Elapsed(UINT32_MAX - 49U, 50U, 100U))
        Error_Handler();

    /* Tick counter overflow, duration not reached */
    if (Timer_Elapsed(UINT32_MAX - 49U, 49U, 100U))
        Error_Handler();
}

void Test_Debounce_Init(void)
{
    Debounce db = {0};

    /* Initialize with an inactive input */
    Debounce_Init(&db, false, 100U);

    if (db.stable != false)
        Error_Handler();

    if (db.lastRaw != false)
        Error_Handler();

    if (db.changedAt != 100U)
        Error_Handler();

    if (db.rose != false)
        Error_Handler();

    /* Initialize with an active input */
    Debounce_Init(&db, true, 200U);

    if (db.stable != true)
        Error_Handler();

    if (db.lastRaw != true)
        Error_Handler();

    if (db.changedAt != 200U)
        Error_Handler();

    if (db.rose != false)
        Error_Handler();

    /* Test NULL pointer handling */
    Debounce_Init(NULL, false, 0U);
}



void Test_Debounce_Update(void)
{
    Debounce db;

    Debounce_Init(&db, false, 0U);

    /* Button initially released */
    if (Debounce_Update(&db, false, 0U))
        Error_Handler();

    /* Button pressed at 10 ms */
    if (Debounce_Update(&db, true, 10U))
        Error_Handler();

    /* Button bounces back at 15 ms */
    if (Debounce_Update(&db, false, 15U))
        Error_Handler();

    /* Button pressed again at 20 ms */
    if (Debounce_Update(&db, true, 20U))
        Error_Handler();

    /* Just before debounce duration */
    if (Debounce_Update(&db, true, 20U + DEBOUNCE_MS - 1U))
        Error_Handler();

    /* Debounce duration reached */
    if (!Debounce_Update(&db, true, 20U + DEBOUNCE_MS))
        Error_Handler();

    /* Button released */
    if (!Debounce_Update(&db, false, 100U))
        Error_Handler();

    /* Release accepted after debounce duration */
    if (Debounce_Update(&db, false, 100U + DEBOUNCE_MS))
        Error_Handler();

    /* Test NULL pointer handling */
    if (Debounce_Update(NULL, true, 0U))
        Error_Handler();
}

void Test_Debounce_Pressed(void)
{
    Debounce db;

    Debounce_Init(&db, false, 0U);

    /* No button press */
    if (Debounce_Pressed(&db))
        Error_Handler();

    /* Button pressed, but not yet accepted */
    Debounce_Update(&db, true, 10U);

    if (Debounce_Pressed(&db))
        Error_Handler();

    /* Button press accepted */
    Debounce_Update(&db, true, 10U + DEBOUNCE_MS);

    if (!Debounce_Pressed(&db))
        Error_Handler();

    /* Button is still held */
    Debounce_Update(&db, true, 100U);

    if (Debounce_Pressed(&db))
        Error_Handler();

    /* Button released */
    Debounce_Update(&db, false, 200U);
    Debounce_Update(&db, false, 200U + DEBOUNCE_MS);

    if (Debounce_Pressed(&db))
        Error_Handler();

    /* Button pressed a second time */
    Debounce_Update(&db, true, 300U);
    Debounce_Update(&db, true, 300U + DEBOUNCE_MS);

    if (!Debounce_Pressed(&db))
        Error_Handler();

    /* Test NULL pointer handling */
    if (Debounce_Pressed(NULL))
        Error_Handler();
}

void Test_Debounce(void)
{
    Debounce ped1;
    Debounce ped2;

    uint32_t now = HAL_GetTick();
    uint32_t start1 = 0;
    uint32_t start2 = 0;
    uint32_t lights = 0;

    Debounce_Init(&ped1, Inputs_ReadPed(PL1_SW), now);
    Debounce_Init(&ped2, Inputs_ReadPed(PL2_SW), now);

    while (1)
    {
        now = HAL_GetTick();

        // Update debounce filters
        Debounce_Update(&ped1, Inputs_ReadPed(PL1_SW), now);
        Debounce_Update(&ped2, Inputs_ReadPed(PL2_SW), now);

        // Detect new button presses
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

        // Turn off LEDs after 200 ms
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

