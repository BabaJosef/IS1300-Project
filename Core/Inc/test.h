/*
 * test.h
 *
 *  Created on: Dec 2, 2026
 *      Author: Josef Shahho
 */

#ifndef INC_TEST_H_
#define INC_TEST_H_

void test_program(void);

void Test_SR_Init(void);

void Test_SR_Write(void);

void Test_SR_Bits(void);

void Test_SR_LEDs(void);

void Test_Read_Pedestrian(void);

void Test_Read_Car(void);

void Test_Config_SetDefaults(void);
void Test_Timer_Elapsed(void);

void Test_Debounce_Init(void);
void Test_Debounce_Update(void);
void Test_Debounce_Pressed(void);

void Test_Debounce(void);


#endif /* INC_TEST_H_ */
