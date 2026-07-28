/*
*
*   uart3.c
*
*
*
*   @author
*   @date
*/

// The "???" placeholders should be the same as in your uart.c file.
// The "?????" placeholders are new in this file and must be replaced.

#include "Uart3.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>
#include "Timer.h"
#include <inc/tm4c123gh6pm.h>
#include "lcd.h"
#include "open_interface.h"
//#include "movement.h"
#include "button.h"
#include "driverlib/interrupt.h"
#include "ADC.h"
#include "ping.h"
//#include "servo.h"



// These variables are declared as examples for your use in the interrupt handler.
volatile int command_byte3 = -1; // byte value for special character used as a command
volatile int command_flag3 = 0; // flag to tell the main program a special command was received

void uart3_init(void) {

    SYSCTL_RCGCUART_R |= 0x08;  // Enable UART3 clock (bit 3)
    SYSCTL_RCGCGPIO_R |= 0x04;  // Enable GPIOC clock (bit 2)
    while ((SYSCTL_PRUART_R & 0x08) == 0) {}; // Wait for UART3
    while ((SYSCTL_PRGPIO_R & 0x04) == 0) {}; // Wait for Port C




    GPIO_PORTC_AFSEL_R |= 0xC0;       // Enable alt functions on PC6, PC7 (0b11000000)
    GPIO_PORTC_PCTL_R &= ~0xFF000000; // Clear PCTL bits for PC6, PC7
    GPIO_PORTC_PCTL_R |= 0x11000000; // Set PCTL to UART3 for PC6, PC7
    GPIO_PORTC_DEN_R |= 0xC0;       // Enable digital I/O on PC6, PC7

    UART3_CTL_R &= ~UART_CTL_UARTEN;   // Disable UART3 during config

    UART3_IBRD_R = 3;    // Integer  part of BRD
    UART3_FBRD_R = 58;   // Fractional part of BRD

    UART3_LCRH_R = UART_LCRH_WLEN_8;   // 8-bit, no parity, 1 stop bit, no FIFO
    UART3_CC_R = 0x0;                // Use system clock

    UART3_CTL_R |= UART_CTL_UARTEN | UART_CTL_RXE | UART_CTL_TXE;  // Enable UART3, RX and TX



    UART3_ICR_R = UART_ICR_RXIC;       // Clear RX interrupt flag
    UART3_IM_R |= UART_IM_RXIM;       // Enable RX interrupt

    NVIC_PRI15_R = (NVIC_PRI15_R & 0xFF0FFFFF) | 0x00200000; // Set priority 1
    NVIC_EN1_R |= (1 << (59 - 32));     // Enable IRQ 59 (UART3) in NVIC

    IntRegister(INT_UART3, UART3_Handler);  // Set ISR
    IntMasterEnable();                      // Enable global interrupts


    //re-enable UART1 and also enable RX, TX (three bits)
    //note from the datasheet UARTCTL register description:
    //RX and TX are enabled by default on reset
    //Good to be explicit in your code
    //Be careful to not clear RX and TX enable bits
    //(either preserve if already set or set them)
    UART3_CTL_R = 0b1100000001;

}

void uart3_sendChar(char data) {
    // Wait until TX FIFO is empty (TXFE = 1 means empty)
    while ((UART3_FR_R & UART_FR_TXFE) == 0) {
    }
    // Send the data to the UART data register
    UART3_DR_R = data;
}


char uart3_receive(void) {
    // DO NOT USE this busy-wait function if using RX interrupts
    char data = 0;
    // Wait until RX FIFO is not empty (RXFF = 1 means it's full)
    while ((UART3_FR_R & UART_FR_RXFF) == 0) {
    }
    // Read the byte from the UART data register
    data = (char)(UART3_DR_R & 0xFF);

    return data;
}


char uart3_receive_nonblocking(void) {
    char data = 0;
    static char prev = '\0';

    // Read the byte from the UART data register
    data = (char)(UART3_DR_R & 0xFF);

    // Check if the data is the same as the previous one (simple debouncing)
    if (prev == data) {
        data = '\0'; // No new data
    }
    else {
        prev = data; // Update previous byte
    }

    return data;
}

void uart3_sendStr(const char* data) {
    while (*data != '\0') {
        uart3_sendChar(*data);
        data++;
    }
}


// Interrupt handler for receive interrupts
void UART3_Handler(void) {
    char byte_received;

    // Check if the handler was called due to RX event
    if (UART3_MIS_R & UART_MIS_RXMIS) {
        // Byte was received in the UART data register
        // Clear the RX trigger flag (clear by writing 1 to ICR)
        UART3_ICR_R |= UART_ICR_RXIC;

        // Read the byte received from UART3_DR_R and echo it back to the sender
        byte_received = (char)(UART3_DR_R & 0xFF);
        uart3_sendChar(byte_received);

        // If byte received is a carriage return, send a newline character back
        if (byte_received == '\r') {
            uart3_sendChar('\n');
        }
        else {
            // Handle other special characters as needed
            // Code to update global shared variables
            // DO NOT PUT TIME-CONSUMING CODE IN AN ISR
            if (byte_received == command_byte3) {
                command_flag3 = 1;
            }
        }
    }
}

