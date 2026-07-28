/**
 * lab4_template.c
 *
 * Template file for CprE 288 lab 4
 *
 * @author Zhao Zhang, Chad Nelson, Zachary Glanz
 * @date 08/14/2016
 */

#include "button.h"
#include "Timer.h"
#include "lcd.h"
#include "cyBot_uart.h"  // Functions for communicating between CyBot and Putty (via UART)
                         // PuTTy: Baud=115200, 8 data bits, No Flow Control, No Parity, COM1


#define REPLACEME 0

void printChar( char ch);
void sendString(const char *str);
int main(void) {
	button_init();
	timer_init(); // Must be called before lcd_init(), which uses timer functions
	lcd_init();
	            // Don't forget to initialize the cyBot UART before trying to use it
    cyBot_uart_init();


	
	while(1)
	{

     if( button_getButton()==1){
         printChar('1');
         while (button_getButton()==1){

         }

     }
     else if( button_getButton()==2){
           printChar('2');
           while (button_getButton()==2){}
       }
     else if( button_getButton()==3){
         printChar('3');
         while (button_getButton()==3){

              }

          }
     else if( button_getButton()==4){
              printChar('4');
              while (button_getButton()==4){

              }
          }


	}

}
void printChar(char ch){


           char send[100];

           if(ch!='\0'){
           sprintf(send, "Button %c Pressed \r\n", ch);
           sendString(send);
           }

}
void sendString(const char *str){
    while(*str!='\0'){
        cyBot_sendByte(*str);
        str++;
    }
}
