/*
*
*   uart-interrupt.c
*
*
*
*   @author
*   @date
*/

#include <inc/tm4c123gh6pm.h>
#include <stdint.h>
#include <stdbool.h>
#include "driverlib/interrupt.h"
#include "uart-interrupt.h"

// These variables are declared as examples for use in the interrupt handler.
volatile char command_byte = -1; // byte value for special character used as a command
volatile int command_flag = 0;   // flag to tell the main program a special command was received

void uart_interrupt_init(void){
    // Enable clock to GPIO port B
    SYSCTL_RCGCGPIO_R |= 0x02;

    // Enable clock to UART1
    SYSCTL_RCGCUART_R |= 0x02;

    // Wait for GPIOB and UART1 peripherals to be ready
    while ((SYSCTL_PRGPIO_R & 0x02) == 0) {};
    while ((SYSCTL_PRUART_R & 0x02) == 0) {};

    // Enable digital functionality on port B pins
    GPIO_PORTB_DEN_R |= 0x03;

    // Enable alternate functions on port B pins
    GPIO_PORTB_AFSEL_R |= 0x03;

    // Enable UART1 Rx and Tx on port B pins
    GPIO_PORTB_PCTL_R = (GPIO_PORTB_PCTL_R & ~0x000000FF) | 0x00000011;

    // Calculate baud rate for 115200 with 16 MHz system clock
    uint16_t iBRD = 8;    // Integer part
    uint16_t fBRD = 44;   // Fractional part

    // Turn off UART1 while setting it up
    UART1_CTL_R &= ~0x01;

    // Set baud rate
    UART1_IBRD_R = iBRD;
    UART1_FBRD_R = fBRD;

    // Set frame, 8 data bits, 1 stop bit, no parity, no FIFO
    UART1_LCRH_R = 0x60;

    // Use system clock as source
    UART1_CC_R = 0x0;

    ////// Enable interrupts //////

    // Clear RX interrupt flag (clear by writing 1 to ICR)
    UART1_ICR_R |= 0x10;

    // Enable RX raw interrupts in interrupt mask register
    UART1_IM_R |= 0x10;

    // NVIC setup: set priority of UART1 interrupt to 1 in bits 21-23
    NVIC_PRI1_R = (NVIC_PRI1_R & 0xFF0FFFFF) | 0x00200000;

    // NVIC setup: enable interrupt for UART1, IRQ #6, set bit 6
    NVIC_EN0_R |= 0x40;

    // Tell CPU to use ISR handler for UART1
    IntRegister(INT_UART1, UART1_Handler);

    // Globally allow CPU to service interrupts
    IntMasterEnable();

    // Re-enable UART1 and also enable RX, TX
    UART1_CTL_R |= 0x301;
}

void uart_sendChar(char data){
    while ((UART1_FR_R & 0x20) != 0); // Wait until Tx buffer is not full
    UART1_DR_R = data;
}

void uart_sendStr(const char *data){
    while (*data) {
        uart_sendChar(*data++);
    }
}

// Interrupt handler for receive interrupts
void UART1_Handler(void)
{
    char byte_received;
    // Check if handler called due to RX event
    if (UART1_MIS_R & 0x10)
    {
        // Clear the RX trigger flag (clear by writing 1 to ICR)
        UART1_ICR_R |= 0x10;

        // Read the byte received from UART1_DR_R and echo it back to PuTTY
        byte_received = (char)(UART1_DR_R & 0xFF);
        uart_sendChar(byte_received);

        // If byte received is a carriage return
        if (byte_received == '\r')
        {
            // Send a newline character back to PuTTY
            uart_sendChar('\n');
        }
        else
        {
            // Code to handle any other special characters
            if (byte_received == command_byte)
            {
                command_flag = 1;
            }
        }
    }
}
