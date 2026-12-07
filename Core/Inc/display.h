/**
 * @file    display.h
 * @brief   OLED display for Task 4: remaining waiting times as bars.
 * @author  Bryan, Josef
 * @date    2026-12-07
 */

#ifndef INC_DISPLAY_H_
#define INC_DISPLAY_H_

#include <stdint.h>

/** Number of bars on the display: P1 W1 P2 W2 G1 R1 G2 R2. */
#define DISPLAY_NUM_BARS  8U

/** Height of a full bar in pixels (the bottom row holds the labels). */
#define DISPLAY_BAR_MAX   52U

void    Display_Init(void);
void    Display_DrawBars(const uint32_t remaining[DISPLAY_NUM_BARS],
                         const uint32_t total[DISPLAY_NUM_BARS]);
uint8_t Display_BarHeight(uint32_t remaining, uint32_t total, uint8_t maxHeight);

#endif /* INC_DISPLAY_H_ */
