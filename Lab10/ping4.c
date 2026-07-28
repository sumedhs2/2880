/*#include "ping.h"

#include <stdint.h>
#include <inc/tm4c123gh6pm.h>
#include <math.h>
#include <stdio.h>
#include "uart.h"
#include "Timer.h"
#include "lcd.h"

volatile uint32_t rising_time = 0;
volatile uint32_t falling_time = 0;
volatile uint8_t edge_flag = 0;  // 0: waiting for rising edge, 1: waiting for falling edge

void ping_init(void) {
    // Enable clock to Timer 3 and GPIOB
    SYSCTL_RCGCTIMER_R |= (1 << 3);
    SYSCTL_RCGCGPIO_R |= (1 << 1);
    
    while ((SYSCTL_PRGPIO_R & (1 << 3)) == 0); // Wait for GPIOB to be ready

    // Configure PB3 as Timer3B CCP input (T3CCP1)
    GPIO_PORTB_AFSEL_R |= (1 << 3);    // Enable alternate function
    GPIO_PORTB_PCTL_R = (GPIO_PORTB_PCTL_R & ~0x0000F000) | 0x00007000; // Set PB3 as T3CCP1
    GPIO_PORTB_DEN_R |= (1 << 3);      // Enable digital function
    GPIO_PORTB_DIR_R &= ~(1 << 3);     // Set PB3 as input

    // Disable Timer 3B before configuration
    TIMER3_CTL_R &= ~(1 << 8);  

    // Configure Timer 3B in 16-bit mode, input edge-time mode
    TIMER3_CFG_R = 0x04;  
    TIMER3_TBMR_R = 0x07;  // Capture mode, edge-time, count-down

    // Prescaler for 24-bit timer (extend from 16-bit)
    TIMER3_TBPR_R = 0xFF;
    TIMER3_TBILR_R = 0xFFFF;

    // Capture both rising and falling edges
    TIMER3_CTL_R |= (1 << 10) | (1 << 9); 

    // Enable Timer 3B capture event interrupt
    TIMER3_IMR_R |= (1 << 10); 
    NVIC_EN1_R |= (1 << (39 - 32));  // Enable IRQ39 for Timer 3B

    // Enable Timer 3B
    TIMER3_CTL_R |= (1 << 8);  
}

void ping_trigger(void) {
    // Configure PB3 as digital output
    GPIO_PORTB_AFSEL_R &= ~(1 << 3);  // Disable alternate function
    GPIO_PORTB_PCTL_R &= ~0x0000F000; // Clear PCTL for PB3
    GPIO_PORTB_DIR_R |= (1 << 3);     // Set PB3 as output

    // Send trigger pulse
    GPIO_PORTB_DATA_R &= ~(1 << 3);  // Set PB3 low
    TIMER3_TAILR_R = 80;  // 5 µs delay
    TIMER3_CTL_R |= (1 << 0);
   // while ((TIMER3_RIS_R & 0x1) == 0);
    TIMER3_ICR_R = 0x1;   // Clear timeout flag
    GPIO_PORTB_DATA_R |= (1 << 3);   // Set PB3 high
    TIMER3_TAILR_R = 400; // 10 µs delay
    TIMER3_CTL_R |= (1 << 0);
   // while ((TIMER3_RIS_R & 0x1) == 0);
    TIMER3_ICR_R = 0x1;   // Clear timeout flag
    GPIO_PORTB_DATA_R &= ~(1 << 3);  // Set PB3 low

    // Reconfigure PB3 as Timer3B CCP input
    GPIO_PORTB_AFSEL_R |= (1 << 3);
    GPIO_PORTB_PCTL_R = (GPIO_PORTB_PCTL_R & ~0x0000F000) | 0x00007000;
    GPIO_PORTB_DIR_R &= ~(1 << 3);

    edge_flag = 0;  // Reset edge detection flag
}

float ping_getDistance(void) {
    uint32_t pulse_width;
    
    if (rising_time >= falling_time) {  // Timer overflow correction
         pulse_width =  rising_time - falling_time ;
    } else {
      pulse_width=(rising_time+(0xFFFFFF+1))-falling_time;
    }

    float time_seconds = pulse_width / 16000000.0;  // Convert clock cycles to seconds
    float distance = (time_seconds * 343.0 * 100) / 2;  // Calculate distance in cm

    return distance;
}

void TIMER3B_Handler(void) {
    if (TIMER3_MIS_R & (1 << 10)) {  // Check capture event interrupt
        if (edge_flag == 0) {
            rising_time = (TIMER3_TBR_R & 0xFFFFFF);  // Capture rising edge time
           // TIMER3_ICR_R = (1 << 10);  // Clear interrupt flag
            edge_flag = 1;
        } else {
            falling_time = (TIMER3_TBR_R & 0xFFFFFF);  // Capture falling edge time
             //TIMER3_ICR_R = (1 << 10);
              // Clear interrupt flag
            edge_flag = 2;
        }
        TIMER3_ICR_R = (1 << 10);
    }
}
void sendString(const char *str){
    while(*str!='\0'){
        uart_sendByte(*str); //goes byte by byte sending individual letters to the terminal
        str++;
    }
}*/
