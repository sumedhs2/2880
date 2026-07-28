#include "Timer.h"
#include "lcd.h"
#include <string.h>

int main(void) {
    timer_init(); // Initialize Timer, needed before any LCD screen functions can be called
                  // and enables time functions (e.g. timer_waitMillis)

    lcd_init();   // Initialize the LCD screen. This also clears the screen.

    char message[] = "Microcontrollers are lots of fun! ";
    int message_length = strlen(message);
    int lcd_width = 20; // Assuming the LCD width is 20 characters
    int start_pos = lcd_width - 1; // Start position for the scrolling text

    while (true) {
        for (int i = 0; i < message_length + lcd_width; i++) {
            lcd_setCursorPos(0, 0); // Set cursor to the beginning of the first line
            for (int j = 0; j < lcd_width; j++) {
                int message_index = (i + j) % message_length;
                lcd_putc(message[message_index]);
            }
            timer_waitMillis(300); // Wait for 300 milliseconds
        }
    }

    return 0;
}