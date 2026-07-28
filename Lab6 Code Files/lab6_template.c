/**
 * lab6_template.c
 *
 * Template file for CprE 288 Lab 6
 *
 * @author Diane Rover
 * @date 2/15/2020
 *
 */

#include <stdint.h>
#include "Timer.h"
#include "lcd.h"
#include "cyBot_Scan.h"
#include "uart.h"

void uart_receive_nonblocking_init(void) {
    uart_init(); 
}
char uart_receive_nonblocking(void) {
    if (UART1_FR_R & 0x10) { 
        return 0;
    } else {
        return (char)(UART1_DR_R & 0xFF);
    }
}

int main(void) {
    timer_init();
    lcd_init();   
    uart_receive_nonblocking_init();

    lcd_printf("UART Ready");

    while (1) {
        char received = uart_receive_nonblocking(); 

        if (received) {
            uart_sendChar(received); 

            if (received == 'g') {
                lcd_printf("Starting scan...");
               
            } else if (received == 's') {
                lcd_printf("Stopping scan...");
                
            }
        }
    }
    return 0;
}
