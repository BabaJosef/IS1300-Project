/**
 * @file    hwtest.h
 * @brief   Manual hardware tests: check the shift registers and inputs by
 *          looking at the LEDs. Each test runs forever.
 * @author  Bryan, Josef
 * @date    2026-12-07
 */

#ifndef INC_HWTEST_H_
#define INC_HWTEST_H_

void Test_SR_Init(void);
void Test_SR_Write(void);
void Test_SR_Bits(void);
void Test_SR_LEDs(void);
void Test_Read_Pedestrian(void);
void Test_Read_Car(void);
void Test_DebounceButtons(void);

#endif /* INC_HWTEST_H_ */
