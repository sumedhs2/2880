#ifndef ADC_H
#define ADC_H

#include <stdint.h>

void ADC_Init(void);
uint16_t ADC_Read(void);
float ADC_GetVoltage(void);
void ADC_Calibrate(float *m, float *b);
float ADC_GetDistance(float m, float b);
void sendString(const char *str);

#endif
