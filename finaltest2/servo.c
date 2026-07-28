/*

 * servo.c

 *

 *  Created on: Apr 10, 2025

 *      Author: aebeagle

 */



#include "servo.h"
#include "Timer.h"
#include "lcd.h"
#include <stdint.h>
#include "button.h"
#include <stdbool.h>
#include "inc/tm4c123gh6pm.h"
#include <math.h>



// Calibration values (adjust these based on your servo's actual behavior)

#define RIGHT_VAL 6960   // 0 degrees position (1ms pulse)

#define LEFT_VAL 34160   // 180 degrees position (2ms pulse)

#define CENTER_VAL ((LEFT_VAL + RIGHT_VAL)/2)  // 90 degrees position (1.5ms pulse)



// Global variables

volatile double current_position = 90;

volatile bool turning_left = false; // false = counter-clockwise

volatile bool servo_moved = false;

volatile int print_index = 0;

volatile bool calibrated = false;

volatile double right_cal = 7000;

volatile double left_cal = 36000;



void servo_init(void) {

       SYSCTL_RCGCGPIO_R |= 0b10;  // enable clock on PORT B of GPIO
       SYSCTL_RCGCTIMER_R |= 0b10; // enable clock for timer 1
       while ((SYSCTL_PRGPIO_R & 0b10) == 0) {};// wait for ready on PORT B

       GPIO_PORTB_DIR_R |= 0b100000;    // set PB5 to output
       GPIO_PORTB_DEN_R |= 0b100000;    // enable digital output on PB5

       GPIO_PORTB_AFSEL_R |= 0b100000; // enable alt function on PB5
       GPIO_PORTB_PCTL_R &= 0xFF7FFFFF;  // set alt function as T3CCP1 function
       GPIO_PORTB_PCTL_R |= 0x700000;  // ... on PB3 (set bits [15..12] to 7) // correct to PB5

       //--------- TIMER SETUP ----------//
       TIMER1_CTL_R &= ~0x100; // disable Timer during startup
       TIMER1_CFG_R = 0x4;     // using 16bit with prescaler
       TIMER1_TBMR_R |= 0b1010;
       TIMER1_TBMR_R &= ~0b0101; // configure Timer B Mode for PWM one-shot
       TIMER1_CTL_R &= ~0x4000; //noniverted

       TIMER1_TBILR_R = 0xE200; //320000 // Loads the starting count value into timer (max value bc
                                // we are counting down)
       TIMER1_TBPR_R = 0x4;      // Loads the starting count value into the remaining 8bit prescaler
                                // (max because we're counting down) (0x04e200)
       TIMER1_TBMATCHR_R = 0xC000; // 20ms low pulse width
       TIMER1_TBPMR_R = 0x4;

       TIMER1_CTL_R |= 0x100; // re-enable Timer B

       uint32_t pulse_width = (LEFT_VAL - RIGHT_VAL ) /2 + RIGHT_VAL;
       uint32_t match = 320000 - (pulse_width);

       TIMER1_TBMATCHR_R = match & 0xFFFF;
       TIMER1_TBPMR_R = (match >> 16) & 0xFF;


       TIMER1_CTL_R |= TIMER_CTL_TBEN; // Enable Timer B

}



void servo_move(double degrees) {

    if(degrees > 180){degrees = 180;}
    if(degrees < 0){degrees = 0;}

    uint32_t pulse_width = (LEFT_VAL - RIGHT_VAL ) * degrees / 180 + RIGHT_VAL;
    uint32_t match = 320000 - (pulse_width);

    TIMER1_TBMATCHR_R = match & 0xFFFF;
    TIMER1_TBPMR_R = (match >> 16) & 0xFF;

    current_position = degrees;
    //lcd_printf("%d", pulse_width);

}

//turns the servo left or right based on "turning_left"
//Increases the servo by "degrees"
//waits "millis" amount of time in between degrees
void servo_LR(int degrees, int millis){
    int i = 0;
    for(i = 0; i < degrees; i++){
        current_position = turning_left ? current_position + 1 : current_position - 1;
        servo_move(current_position);
        timer_waitMillis(millis);
    }
}


void button_move(void) {
    uint8_t button = button_getButton();

    switch (button) {
        //Increases position by one degree, either cw or ccw
        //waits 10ms
        case 1:
            servo_LR(1, 10);
            break;

        //Increases position by five degrees, either cw or ccw
        //waits 100ms
        case 2:
            servo_LR(5, 20);
            break;

        //toggles direction
        //waits 300ms
        case 3:
            turning_left = !turning_left;
            lcd_printf("Direction: %s", turning_left ? "Left" : "Right");
            timer_waitMillis(300);
            break;

        //Moves to max location, based on direction
        case 4:
            servo_move(turning_left ? 180 : 0);
            break;
    }

    lcd_printf("Degree: %.0f", current_position);
}

void cal_move(double degrees) {

    if(degrees > 180){degrees = 180;}
    if(degrees < 0){degrees = 0;}

    uint32_t pulse_width = (left_cal - right_cal ) * degrees / 180 + right_cal;
    uint32_t match = 320000 - (pulse_width);

    TIMER1_TBMATCHR_R = match & 0xFFFF;
    TIMER1_TBPMR_R = (match >> 16) & 0xFF;

    current_position = degrees;
    //lcd_printf("%d", pulse_width);
}

void cal_LR(int increase, int millis){
    if(print_index == 0){
        right_cal = turning_left ? right_cal + increase : right_cal - increase;
        cal_move(0);
        //lcd_printf("Right Cal: %.2f", right_cal);
    }
    if(print_index == 1){
        left_cal = turning_left ? left_cal + increase : left_cal - increase;
        cal_move(180);
        //lcd_printf("Left Cal: %.2f", left_cal);
    }
}



void servo_cal(void) {
    char right_str[20];
    char left_str[20];
    while(!calibrated){
    uint8_t button = button_getButton();


    switch (print_index){
        case 0:{
            lcd_line_print("Use B1&2 to move", "Press B4 when square", "to the right", "");
            //lcd_printf("Right Cal: %.2f", right_cal);
            break;
        }
        case 1:{
            sprintf(right_str, "RIGHT_VAL = %.0f", right_cal);
            lcd_line_print(right_str, "Use B1&2 to move", "Press B4 when square", "to the left");
            //lcd_printf("Left Cal: %.2f", left_cal);
            break;
        }
        case 2:{
            sprintf(left_str, "LEFT_VAL = %.0f", left_cal);
            lcd_line_print(right_str, left_str, "", "");
            break;
        }
        case 3:{
            calibrated = true;
            //lcd_clear();
            return;
        }

    }

    switch (button) {
        //Increases position by one degree, either cw or ccw
        //waits 10ms
        case 1:
            turning_left = true;
            cal_LR(10, 5);
            break;

        //Increases position by five degrees, either cw or ccw
        //waits 100ms
        case 2:
            turning_left = false;
            cal_LR(10, 5);
            break;

        //toggles direction
        //waits 300ms
        case 3:
            turning_left = !turning_left;
            lcd_printf("Direction: %s", turning_left ? "Left" : "Right");
            timer_waitMillis(300);
            break;

        //Moves to max location, based on direction
        case 4:
            print_index += 1;
            timer_waitMillis(300);
            lcd_clear();
            break;
    }

    //lcd_printf("Degree: %.0f", current_position);
    }
}

