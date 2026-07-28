/**
 * lab6-interrupt_template.c
 *
 * Template file for CprE 288 Lab 6
 *
 *
 */

#include <stdint.h>
#include <stdbool.h>
#include "Timer.h"
#include "lcd.h"
#include "cyBot_Scan.h"
#include "uart-interrupt.h"
#include "driverlib/interrupt.h"

volatile char command_byte = 's'; 
volatile int command_flag = 0;    

void process_command(char command) {
    if (command == 'g') {
        lcd_printf("Starting scan...");
      
    } else if (command == 's') {
        lcd_printf("Stopping scan...");
      
    }
}

int main(void) {
    timer_init(); 
    lcd_init();  
    uart_interrupt_init(); 
    lcd_printf("UART Interrupt Ready");

    while (1) {
        if (command_flag) { 
            process_command(command_byte); 
            command_flag = 0; // Reset flag
        }
    }
    return 0;
}
