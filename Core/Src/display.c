/**
 * @file    display.c
 * @brief   OLED display for Task 4: draws eight bars that shrink as the
 *          remaining waiting times run out. Uses the stm32-ssd1306 library.
 * @author  Bryan, Josef
 * @date    2026-12-07
 */

/* Includes ------------------------------------------------------------------*/
#include "display.h"
#include "ssd1306.h"
#include "ssd1306_fonts.h"

/* Private defines -----------------------------------------------------------*/
#define SLOT_WIDTH   16U   /**< Horizontal space per bar, in pixels (128 / 8). */
#define BAR_WIDTH    12U   /**< Width of a bar, in pixels. */
#define BAR_TOP      0U    /**< Top row of the bar area. */
#define LABEL_ROW    56U   /**< Top row of the labels (6x8 font). */

/* Private variables ---------------------------------------------------------*/

/** Labels under the bars, in the order of the remaining[] array. */
static char *const labels[DISPLAY_NUM_BARS] = {
    "P1", "W1", "P2", "W2", "G1", "R1", "G2", "R2"
};

/* Public functions ----------------------------------------------------------*/

/**
 * @brief  Initialise the OLED and clear it.
 *
 * Call once at start-up, after MX_SPI2_Init().
 */
void Display_Init(void)
{
    ssd1306_Init();
    ssd1306_Fill(Black);
    ssd1306_UpdateScreen();
}

/**
 * @brief  Height of a bar for a remaining time.
 *
 * Pure logic: scales @p remaining out of @p total to 0..@p maxHeight.
 *
 * @param  remaining  Time left, in ms.
 * @param  total      Full length of the timer, in ms.
 * @param  maxHeight  Height of a full bar, in pixels.
 * @return Bar height in pixels; 0 if @p total is 0, @p maxHeight if
 *         @p remaining is larger than @p total.
 */
uint8_t Display_BarHeight(uint32_t remaining, uint32_t total, uint8_t maxHeight)
{
    if (total == 0U) {
        return 0U;
    }
    if (remaining >= total) {
        return maxHeight;
    }
    return (uint8_t)((remaining * maxHeight) / total);
}

/**
 * @brief  Draw all eight bars with their labels and send them to the OLED.
 *
 * Each bar is an outline that fills from the bottom in proportion to
 * the time left. Takes about 4 ms (1 KB over SPI2).
 *
 * @param  remaining  Time left per bar, in ms (order P1 W1 P2 W2 G1 R1 G2 R2).
 * @param  total      Full length per bar, in ms (same order).
 */
void Display_DrawBars(const uint32_t remaining[DISPLAY_NUM_BARS],
                      const uint32_t total[DISPLAY_NUM_BARS])
{
    const uint8_t bottom = BAR_TOP + DISPLAY_BAR_MAX;

    ssd1306_Fill(Black);

    for (uint8_t i = 0U; i < DISPLAY_NUM_BARS; i++) {
        uint8_t x1 = (uint8_t)(i * SLOT_WIDTH + (SLOT_WIDTH - BAR_WIDTH) / 2U);
        uint8_t x2 = (uint8_t)(x1 + BAR_WIDTH - 1U);
        uint8_t h  = Display_BarHeight(remaining[i], total[i], DISPLAY_BAR_MAX);

        ssd1306_DrawRectangle(x1, BAR_TOP, x2, bottom, White);
        if (h > 0U) {
            ssd1306_FillRectangle(x1, (uint8_t)(bottom - h), x2, bottom, White);
        }

        ssd1306_SetCursor(x1, LABEL_ROW);
        ssd1306_WriteString(labels[i], Font_6x8, White);
    }

    ssd1306_UpdateScreen();
}
