/**
 * @file    hardware.h
 * @brief   Hardware interface and timing configuration for the
 *          IS1300 traffic light shield.
 * @author  Bryan, Josef
 * @date    2026-12-04
 */

#ifndef INC_HARDWARE_H_
#define INC_HARDWARE_H_

#include <stdint.h>
#include <stdbool.h>

/* Defines -------------------------------------------------------------------*/

/** Time an input must stay unchanged before it is accepted, in ms. */
#define DEBOUNCE_MS  20U

/** PWM compare value for full LED brightness (TIM3 period is 1000 counts). */
#define LED_PWM_FULL  1000U

/** Largest reading of the 12-bit ADC. */
#define ADC_MAX       4095U

/** @name Shift register bit masks
 *  Bit n of the 24-bit LED word drives output Qn of U1 (bits 0-7),
 *  U2 (bits 8-15) or U3 (bits 16-23). Combine masks with | and pass
 *  the result to SR_Write(). Q6 and Q7 of each chip are unused.
 *  @{
 */
#define TL1_RED     (1UL << 0)  /**< Traffic light 1, red. */
#define TL1_YELLOW  (1UL << 1)  /**< Traffic light 1, yellow (orange). */
#define TL1_GREEN   (1UL << 2)  /**< Traffic light 1, green. */
#define PL1_RED     (1UL << 3)  /**< Pedestrian light 1, red. */
#define PL1_GREEN   (1UL << 4)  /**< Pedestrian light 1, green. */
#define PL1_BLUE    (1UL << 5)  /**< Pedestrian light 1, blue indicator. */

#define TL2_RED     (1UL << 8)  /**< Traffic light 2, red. */
#define TL2_YELLOW  (1UL << 9)  /**< Traffic light 2, yellow (orange). */
#define TL2_GREEN   (1UL << 10) /**< Traffic light 2, green. */
#define PL2_RED     (1UL << 11) /**< Pedestrian light 2, red. */
#define PL2_GREEN   (1UL << 12) /**< Pedestrian light 2, green. */
#define PL2_BLUE    (1UL << 13) /**< Pedestrian light 2, blue indicator. */

#define TL3_RED     (1UL << 16) /**< Traffic light 3, red. */
#define TL3_YELLOW  (1UL << 17) /**< Traffic light 3, yellow (orange). */
#define TL3_GREEN   (1UL << 18) /**< Traffic light 3, green. */
#define TL4_RED     (1UL << 19) /**< Traffic light 4, red. */
#define TL4_YELLOW  (1UL << 20) /**< Traffic light 4, yellow (orange). */
#define TL4_GREEN   (1UL << 21) /**< Traffic light 4, green. */
/** @} */

/** @name Input numbers for Inputs_ReadCar() and Inputs_ReadPed()
 *  @{
 */
#define TL1_CAR  1U  /**< Car switch at traffic light 1. */
#define TL2_CAR  2U  /**< Car switch at traffic light 2. */
#define TL3_CAR  3U  /**< Car switch at traffic light 3. */
#define TL4_CAR  4U  /**< Car switch at traffic light 4. */
#define PL1_SW   1U  /**< Button at pedestrian crossing 1. */
#define PL2_SW   2U  /**< Button at pedestrian crossing 2. */
/** @} */

/* Types ---------------------------------------------------------------------*/

/** Timing values for the traffic light state machines, all in ms. */
typedef struct {
    uint32_t toggleFreq;      /**< Pedestrian indicator toggle period. */
    uint32_t pedestrianDelay; /**< Button press until crossing cars are red. */
    uint32_t walkingDelay;    /**< Time the pedestrian signal stays green. */
    uint32_t orangeDelay;     /**< Time a car signal stays orange. */
    uint32_t greenDelay;      /**< Green phase length when no cars are active. */
    uint32_t redDelayMax;     /**< Longest a car waits at red while others drive. */
} TimingConfig;

/** State of one debounced input. */
typedef struct {
    bool     stable;     /**< Debounced (accepted) state. */
    bool     lastRaw;    /**< Raw reading from the previous update. */
    uint32_t changedAt;  /**< Tick when the raw reading last changed. */
    bool     rose;       /**< Stable state went false to true in the last update. */
} Debounce;

/* Functions -----------------------------------------------------------------*/

/* Configuration and timing */
void Config_SetDefaults(TimingConfig *cfg);
bool Timer_Elapsed(uint32_t start, uint32_t now, uint32_t duration);
uint32_t Timer_Remaining(uint32_t start, uint32_t now, uint32_t duration);

/* Debounce */
void Debounce_Init(Debounce *db, bool initial, uint32_t now);
bool Debounce_Update(Debounce *db, bool raw, uint32_t now);
bool Debounce_Pressed(const Debounce *db);

/* Shift register output */
void SR_Init(void);
void SR_Write(uint32_t data);

/* Inputs */
bool Inputs_ReadCar(uint8_t lane);
bool Inputs_ReadPed(uint8_t crossing);

/* Brightness (Task 4) */
void     Pot_Init(void);
uint32_t Pot_Read(void);
uint32_t Brightness_FromAdc(uint32_t adc);
void     LED_SetBrightness(uint32_t compare);

#endif /* INC_HARDWARE_H_ */
