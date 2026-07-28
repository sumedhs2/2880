/**
 * @file lab9_template.c
 * @author
 * Template file for CprE 288 Lab 9
 */

#include "Timer.h"
#include "lcd.h"
#include "ping.h"
#include "uart.h"
#include <stdio.h>
void sendString(const char *str);
// Uncomment or add any include directives that are needed

#warning "Possible unimplemented functions"
#define REPLACEME 0

int main(void) {
	timer_init(); // Must be called before lcd_init(), which uses timer functions
	lcd_init();
	ping_init();
	uart_init();

	//ping_trigger();

	while(1)
	{
	    char send2[100];
	    float distance = ping_getDistance();
	    sprintf(send2, "Distance: %.5f cm\r\n", distance);
	    sendString(send2);
	    timer_waitMillis(50);
      // YOUR CODE HERE


	}

}

void sendString(const char *str){
    while(*str!='\0'){
        uart_sendByte(*str); //goes byte by byte sending individual letters to the terminal
        str++;
    }
}
