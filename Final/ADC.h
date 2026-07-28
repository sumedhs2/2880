/*
 * ADC.h
 *
 *  Created on: Mar 13, 2025
 *      Author: aebeagle
 */

#ifndef ADC_H_
#define ADC_H_

#include <inc/tm4c123gh6pm.h>

void ADC_init(void);
int ADC_Read(void);
double ADC_GetVoltage(void);
void ADC_Calibrate(float *m, float *b);
float ADC_GetDistance(float m, float b);
int returnVal(void);
void powerRegression(double x[], double y[], int n, double *a, double *b);
void calcPowerRegressionEquation(char stringData);
double ir_Calibrator(int zones, int offset, int amount);
double ir_Avg(int angle, int amount);

#endif /* ADC_H_ */
