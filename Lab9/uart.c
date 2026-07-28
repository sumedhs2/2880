/*
*
*   uart.c
*
*
*
*   @author
*   @date
*/

#include <inc/tm4c123gh6pm.h>
#include <stdint.h>
#include "uart.h"

void uart_init(void){
  // Enable clock to GPIO Port B
  SYSCTL_RCGCGPIO_R |= 0x02;

  // Enable clock to UART1
  SYSCTL_RCGCUART_R |= 0x02;

  // Wait for peripherals to be ready
  while ((SYSCTL_PRGPIO_R & 0x02) == 0) {};
  while ((SYSCTL_PRUART_R & 0x02) == 0) {};

  // Enable alternate functions on port B pins
  GPIO_PORTB_AFSEL_R |= 0x03;

  // Enable digital functionality on port B pins
  GPIO_PORTB_DEN_R |= 0x03;

  // Enable UART1 Rx (PB0) and Tx (PB1)
  GPIO_PORTB_PCTL_R = (GPIO_PORTB_PCTL_R & ~0x000000FF) | 0x00000011;

  // Calculate baud rate for 115200 with 16 MHz system clock
  uint16_t iBRD = 8;    // Integer part
  uint16_t fBRD = 44;   // Fractional part

  // Disable UART1 while setting it up
  UART1_CTL_R &= ~0x01;

  // Set baud rate
  UART1_IBRD_R = iBRD;
  UART1_FBRD_R = fBRD;

  // Set frame: 8 data bits, 1 stop bit, no parity, no FIFO
  UART1_LCRH_R = 0x60;

  // Use system clock
  UART1_CC_R = 0x0;

  // Enable UART1, RX, and TX
  UART1_CTL_R = 0x301;
}

void uart_sendByte(char data) {
  while ((UART1_FR_R & 0x20) != 0); // Wait until Tx buffer is not full
  UART1_DR_R = data;
}

char uart_receive(void) {
  while ((UART1_FR_R & 0x10) != 0); // Wait until Rx buffer is not empty
  return (char)(UART1_DR_R & 0xFF);
}

void uart_sendStr(const char *data) {
  while (*data) {
    uart_sendByte(*data++);
  }
}
