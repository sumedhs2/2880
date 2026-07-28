/*
 * ADC.c
 *
 *  Created on: Mar 13, 2025
 *      Author: aebeagle
 */

#include "ADC.h"
#include <inc/tm4c123gh6pm.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include "Timer.h"
#include "lcd.h"
#include "uart-interrupt.h"
#include <stdbool.h>
#include "servo.h"
//#include "movement.h"



void ADC_init(void) {
    uart_interrupt_init();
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

int ADC_Read(void) {
    ADC0_PSSI_R = 0x08;
    while ((ADC0_RIS_R & 0x08) == 0);
    int result = ADC0_SSFIFO3_R & 0xFFF;
    ADC0_ISC_R = 0x08;
    return result;
}

//Return the raw value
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

int returnVal(){
    int resultVal;
    ADC0_PSSI_R = 0x0008;
    while((ADC0_RIS_R & 0x08) == 0){}
    resultVal = ADC0_SSFIFO3_R & 0x00000FFF;
    ADC0_ISC_R = 0x0008;
    return resultVal;
}

void powerRegression(double x[], double y[], int n, double *a, double *b){
        //log transform the data
    double log_x[n], log_y[n];
    int i;
    for(i= 0; i < n; i++){
        log_x[i] = log(x[i]);
        log_y[i] = log(y[i]);
    }

        // 2. Perform linear regression on log-transformed data (log(y) = log(a) + b * log(x))
        double sum_log_x = 0, sum_log_y = 0, sum_log_x_squared = 0, sum_log_x_log_y = 0;
        for (i = 0; i < n; i++) {
            sum_log_x += log_x[i];
            sum_log_y += log_y[i];
            sum_log_x_squared += log_x[i] * log_x[i];
            sum_log_x_log_y += log_x[i] * log_y[i];
        }

        double mean_log_x = sum_log_x / n;
        double mean_log_y = sum_log_y / n;

        // Calculate b (slope)
        *b = (n * sum_log_x_log_y - sum_log_x * sum_log_y) / (n * sum_log_x_squared - sum_log_x * sum_log_x);

        // Calculate log(a) (y-intercept)
        double log_a = mean_log_y - *b * mean_log_x;

        // Calculate a (exponentiate log(a))
        *a = exp(log_a);
}

void calcPowerRegressionEquation(char stringData){
    double IRDist = 0;
    int counter = 0;
    double IRAvg = 0;
    int arrPlace = 0;
double IRScan = returnVal();
bool keepGoing = true;
double a = 0;
double b = 0;
int n = 11;
char buffer[250];

double x[n];
double y[] = {10,15,20,25,30,35,40,45,50,55,60};

 do{
//calibrateIRvals(IRScan, stringData);
timer_waitMillis(1000);
IRAvg += IRScan;
if (counter%4 == 0){
    IRAvg = IRAvg/4;
    x[arrPlace] = IRAvg;
    arrPlace++;
    lcd_printf("IRVal: %.5f, Dist: %.5f, Move obj to %d\n\r" , IRScan, IRDist, (10 + arrPlace*5));
    if (counter > 4){
        timer_waitMillis(10000);
    }
}
counter++;

//IRDist = IRDistCalc(IRScan);
if(counter >= 45){
    keepGoing = false;
}
 } while (keepGoing);
powerRegression(x, y, n, &a, &b);
sprintf(buffer, "Power Regression Equation: y = %.6f * x^%.5f\n", a, b);
uart_sendStr(buffer);
return;
}

//Gets base line value for IR sensor
double IR_Calibrator(int zones, int offset, int amount){
    double calibrator;
    double calisum = 0;
    int angle;
    //char send[100];
    //double IR_Readings[360/Scan_Width];

    for (angle = 0; angle < zones; angle += 1){
        calisum += ir_Avg(angle*180/(zones-1), amount);
    }

    calibrator = (calisum/zones) + offset;
    //sprintf(send, "Calibrated to: %.2f \r\n", calibrator);
    //sendString(send);
    return calibrator;
}

//Averages raw IR values
double ir_Avg(int angle, int amount) {
    servo_move(angle);
    float sum = 0;
    int i;
    for (i = 0; i < amount; i++) {
        sum += ADC_GetVoltage();
    }
    return sum / amount;
}




