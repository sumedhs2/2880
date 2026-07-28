/// Simple 'Hello, world' program
/**
 * This program prints "Hello, world" to the LCD screen
 * @author Chad Nelson
 * @date 06/26/2012
 *
 * updated: phjones 9/3/2019
 * Description: Added timer_init call, and including Timer.h
 */

#include "Timer.h"
#include "lcd.h"
#include<string.h>


int main (void) {

    timer_init(); // Initialize Timer, needed before any LCD screen functions can be called
                  // and enables time functions (e.g. timer_waitMillis)

    lcd_init();   // Initialize the LCD screen.  This also clears the screen.
    int x=19;

    lcd_setCursorPos(x,0);

    // Print "Hello, world" on the LCD
    char message[]= "                   !nuf era stol fo srellortnocorciM ";

    int cur=0;
    int i=0;

    while(true){
        timer_waitMillis(300);
        lcd_setCursorPos(--x,0);
        cur++;
        i++;
        if(cur==20){
            x=19;
            lcd_setCursorPos(x,0);
            cur=0;
        }
        lcd_putc(message[0+i]);
        if(i==strlen(message)){
            i=0;
        }
    }

    //lcd_printf("0123456789ABCDEFGHIJKLM");


    // Replace lcd_printf with lcd_puts
        // step through in debug mode and explain to TA how it works

    // NOTE: It is recommended that you use only lcd_init(), lcd_printf(), lcd_putc, and lcd_puts from lcd.h.
       // NOTE: For time functions, see Timer.h

    return 0;
}
