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
double ADC_GetVoltage(void) {
    return ADC_Read();
}

int returnVal(){
    int resultVal;
    ADC0_PSSI_R = 0x0008;
    while((ADC0_RIS_R & 0x08) == 0){}
    resultVal = ADC0_SSFIFO3_R & 0x00000FFF;
    ADC0_ISC_R = 0x0008;
    return resultVal;
}

//Gets base line value for IR sensor
double ir_Calibrator(int zones, int offset, int amount){
    double calibrator;
    double calisum = 0;
    int angle;
    char send[100];
    //double IR_Readings[360/Scan_Width];
    servo_move(0);
    timer_waitMillis(1000);

    for (angle = 0; angle < zones; angle += 1){
        calisum += ir_Avg(angle*180/(zones-1), amount);
        timer_waitMillis(300);
    }

    calibrator = (calisum/zones) + offset;
    sprintf(send, "Calibrated to: %.2f \r\n", calibrator);
    //uart_sendStr(send);
    servo_move(0);
    timer_waitMillis(1500);
    return calibrator;
}

//Averages raw IR values
double ir_Avg(int angle, int amount) {
    servo_move(angle);
    timer_waitMillis(10);
    char send[100];
    float sum = 0;
    int i;
    for (i = 0; i < amount; i++) {
        sum += ADC_Read();
    }

    sprintf(send, "ADC: %.2f \r\n", sum/amount);
    //uart_sendStr(send);
    return sum / amount;
}




