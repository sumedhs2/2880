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
volatile int i = 0 ;
void sendString(const char *str){
    while(*str!='\0'){
        cyBot_sendByte(*str);
        str++;
    }
}
void scanShit( int angle, cyBOT_Scan_t scan){

    for(; angle<=180;angle+=2){
        cyBOT_Scan(angle,&scan);
        timer_waitMillis(25);
        if(angle==90){
            timer_waitMillis(3000);
        }
        char buffer[100];
        lcd_printf("%d", angle);
        sprintf(buffer,"Angle: %d , PING Distance %f \r\n", angle,scan.sound_dist );
        sendString(buffer);
    }
}

void process_command(void) {

    if (byter == 'g') {
        lcd_printf("Starting scan...");

        i=2;


    } else if (byter == 's') {
        lcd_printf("Stopping scan...");
       i=1;

    }
}

int main(void) {
    timer_init();
    lcd_init();
    uart_interrupt_init();
    cyBOT_init_Scan(0b111);

    while (1) {
        if (command_flag) {
            process_command();
            command_flag = 0; // Reset flag
            while(i==2){
                cyBOT_Scan_t scan;
            int angle;
                for(angle=0; angle<=180;angle+=2){

                                   if(i==0){
                                       angle=180;
                                       break;
                                   }
                                   cyBOT_Scan(angle,&scan);
                                   timer_waitMillis(25);
                                   if(angle==90){
                                       timer_waitMillis(3000);
                                   }
                                   if()
                                   char buffer[100];
                                   lcd_printf("%d", angle);
                                   sprintf(buffer,"Angle: %d , PING Distance %f \r\n", angle,scan.sound_dist );
                                   sendString(buffer);


                           }
            }
        }
    }
    return 0;
}
