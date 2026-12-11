/**
 * @file    test.h
 * @brief   Unit tests for the traffic light project, run on the target
 *          with Test_RunAll() and reported over UART2.
 * @author  Bryan, Josef
 * @date    2026-12-08
 */

#ifndef INC_TEST_H_
#define INC_TEST_H_

/* Run every test suite */
void Test_RunAll(void);

/* Configuration and timing */
void Test_Config_SetDefaults(void);
void Test_Timer_Elapsed(void);
void Test_Timer_Remaining(void);

/* Delay timers */
void Test_DelayTimer_Requests(void);
void Test_SoftTimer_OneShot(void);
void Test_SoftTimer_Periodic(void);

/* Debounce */
void Test_Debounce_Init(void);
void Test_Debounce_Update(void);
void Test_Debounce_Pressed(void);

/* Brightness and display (Task 4) */
void Test_Brightness_FromAdc(void);
void Test_Display_BarHeight(void);

/* Pedestrian crossing (Task 1) */
void Test_Pedestrian_Init(void);
void Test_Pedestrian_Request(void);
void Test_Pedestrian_Indicator(void);
void Test_Pedestrian_IgnoresPressDuringCycle(void);
void Test_Pedestrian_WaitsForCars(void);
void Test_Pedestrian_SecondCrossing(void);
void Test_Pedestrian_Remaining(void);
void Test_Pedestrian_TimerEvents(void);

/* Car crossing (Task 2) */
void Test_CarCrossing_Init(void);
void Test_CarCrossing_NoCars(void);
void Test_CarCrossing_StaysGreen(void);
void Test_CarCrossing_Immediate(void);
void Test_CarCrossing_MaxWait(void);
void Test_CarCrossing_Safety(void);
void Test_CarCrossing_Remaining(void);
void Test_CarCrossing_TimerEvents(void);

/* Complete crossing (Task 3) */
void Test_Crossing_Safety(void);
void Test_Crossing_Remaining(void);
void Test_Crossing_Timers(void);

#endif /* INC_TEST_H_ */
