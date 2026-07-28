#include "adc.h"
#include <inc/tm4c123gh6pm.h>
#include <math.h>
#include <stdio.h>
#include "uart.h"
#include "Timer.h"
#include "lcd.h"
void ADC_Init(void) {
    uart_init();
    SYSCTL_RCGCADC_R |= 0x01;    
    SYSCTL_RCGCGPIO_R |= 0x02;   
    while ((SYSCTL_PRGPIO_R & 0x02) == 0);  

    GPIO_PORTB_DIR_R &= ~0x10;   
    GPIO_PORTB_AFSEL_R |= 0x10;  
    GPIO_PORTB_DEN_R &= ~0x10;   
    GPIO_PORTB_AMSEL_R |= 0x10;  

    ADC0_ACTSS_R &= ~0x08;       
    ADC0_EMUX_R &= ~0xF000;      
    ADC0_SSMUX3_R = 10;          
    ADC0_SSCTL3_R = 0x06;        
    ADC0_ACTSS_R |= 0x08;        
}

uint16_t ADC_Read(void) {
    ADC0_PSSI_R = 0x08;         
    while ((ADC0_RIS_R & 0x08) == 0); 
    uint16_t result = ADC0_SSFIFO3_R & 0xFFF; 
    ADC0_ISC_R = 0x08;           
    return result;
}

float ADC_GetVoltage(void) {
    return (ADC_Read() * 3.3) / 4096.0;
}


void ADC_Calibrate(float *m, float *b) {
    //Bot 8 Values
    float V[] = {1.69444, 1.37259, 1.06802, 0.80844, 0.71185};
    float d[] = {15,20,30,50,70};
    int n = sizeof(V) / sizeof(V[0]);

    float sum_logV = 0, sum_logd = 0, sum_logV_logd = 0, sum_logV2 = 0;
    int i ;
    for (i = 0; i < n; i++) {
        float logV = log10(V[i]);
        float logd = log10(d[i]);
        sum_logV += logV;
        sum_logd += logd;
        sum_logV_logd += logV * logd;
        sum_logV2 += logV * logV;
    }

    *m = (n * sum_logV_logd - sum_logV * sum_logd) / (n * sum_logV2 - sum_logV * sum_logV);
    *b = (sum_logd - (*m) * sum_logV) / n;

    char buffer[100];
    sprintf(buffer, "Calibration: m=%.4f, b=%.4f\r\n", *m, *b);
    //sendString(buffer);
}


float ADC_GetDistance(float m, float b) {
    float V = ADC_GetVoltage();
    float distance = pow(10, b) * pow(V, m);

    char buffer[100];
    sprintf(buffer, "Voltage: %.2f V, Distance: %.2f cm\r\n", V, distance);
    //sendString(buffer);

    return distance;
}
void sendString(const char *str){
    while(*str!='\0'){
        uart_sendByte(*str); //goes byte by byte sending individual letters to the terminal
        str++;
    }
}
