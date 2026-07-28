/**
 * lab5_template.c
 *
 * Template file for CprE 288 Lab 5
 *
 * @author Zhao Zhang, Chad Nelson, Zachary Glanz
 * @date 08/14/2016
 *
 * @author Phillip Jones, updated 6/4/2019
 * @author Diane Rover, updated 2/25/2021, 2/17/2022
 */

#include "button.h"
#include "timer.h"
#include "lcd.h"
#include <string.h>
#include "cyBot_uart.h"  // Functions for communicating between CyBot and Putty (via UART1)
                         // PuTTy: Baud=115200, 8 data bits, No Flow Control, No Parity, COM1

#include "cyBot_Scan.h"  // Scan using CyBot servo and sensors
#include "uart.h"

#warning "Possible unimplemented functions"
#define REPLACEME 0
void sendString(const char *str);
void appendChar(char *str, char c);

int main(void) {
	button_init();
	timer_init(); // Must be called before lcd_init(), which uses timer functions
	lcd_init();
	uart_init();
SYSCTL_RCGCGPIO_R |= 0x00000002;  // Enable clock for Port B
while ((SYSCTL_PRGPIO_R & 0x00000002) == 0) {};  // Wait for Port B to be ready

GPIO_PORTB_DEN_R |= 0x00000003;  // Enable digital functionality for PB0, PB1
GPIO_PORTB_AFSEL_R |=0x00000003; // Enable alternate function for PB0, PB1

GPIO_PORTB_PCTL_R &= 0x000000FF; // Clear PCTL for PB0, PB1
GPIO_PORTB_PCTL_R |= 0x00000011; // Set PB0, PB1 for UART1


while (1){
           char send[100];
           char arrstr[20];
           char putt[100];
           int i=0;
           int j;


              while(i<20){

                  char ch= cyBot_getByte_blocking();
                   if(ch=='\r'){i=20;}
                   j=i+1;
                   cyBot_sendByte(ch);

                   arrstr[i]=ch;
                   sprintf(send, "%s\r\n%d", arrstr,j);
                   lcd_printf(send);
                   i++;

               }
              send[0] ='\0' ;
              sendString("\r\n");
              sendString(arrstr);

              memset(arrstr,0,strlen(arrstr));
              lcd_clear();






}
}

void sendString(const char *str){
    while(*str!='\0'){
        cyBot_sendByte(*str);
        str++;
    }

}
