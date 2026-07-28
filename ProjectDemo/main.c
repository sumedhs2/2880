/// Simple 'Hello, world' program
/**
 * This program prints "Hello, world" to the LCD screen
 * @author Chad Nelson
 * @date 06/26/2012
 *
 * updated: phjones 9/3/2019
 * Description: Added timer_init call, and including Timer.h
 */
#include <stdio.h>
#include <math.h>
#include "Timer.h"
#include "lcd.h"
#include "open_interface.h"
#include "movement.h"
#include "uart-interrupt.h"
#include "button.h"
#include "scan.h"
#include "music.h"
#include "guimsghandler.h"
void manualDrive(char c, oi_t *sensor, oi_t *self);

void main (void) {

//Initialization
    timer_init();
    uart_interrupt_init();
    button_init();
    lcd_init();
    oi_t *sensor_data = oi_alloc();
    oi_init(sensor_data);
    scan_init();
    initialize_pose(sensor_data);
    
    oi_t *self = oi_alloc();  // Allocate memory for the robot interface object
    oi_init(self);

    // Call the function to play the song
    //play_nggyu(self);

   // play_aty(self);
    //servo_cal();

    while(1){
        manualDrive(uart_receive_nonblocking(), sensor_data, self);
    }

    //oi_free(sensor_data); // do this once at the end of main
    return;
}

void manualDrive(char c, oi_t *sensor,  oi_t *self){

    if(c == 'w'){
       bump_forward(sensor, 40, self);
    }
    else if(c == 's'){
        move_backward(sensor, 40);
    }
    else if(c == 'a'){
        turn_left(sensor, 30);
    }
    else if(c == 'd'){
        turn_right(sensor, 30);
    }
    else if (c == 'q'){
        cy_scan(0, 180, 3);
        IRDockSignal(sensor);
    }
    else if (c=='m'){
        play_nggyu(self);
        //play_aty(self);
    }
    else if (c=='n'){
            //play_nggyu(self);
            play_aty(self);
    }
}




