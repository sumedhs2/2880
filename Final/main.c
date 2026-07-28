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
// #include "guimsghandler.h"
#include "AutoDrive.h"

void manualDrive(char c, oi_t *sensor, oi_t *self);


bool run_autonomous_mode = false;

void main (void) {
    // Initialization
    timer_init();
    uart_interrupt_init();
    button_init();
    lcd_init();
    oi_t *sensor_data = oi_alloc();
    oi_init(sensor_data);
    scan_init();
    initialize_pose(sensor_data);
    autonomous_mode_init();

    // oi_t *self = oi_alloc();
    // oi_init(self);

    while(1){
        oi_update(sensor_data);
            char irbuff[100];
            int irleft;
            int irright;
            int iromni;
            irleft = sensor_data->lightBumpCenterLeftSignal;
            iromni = sensor_data->lightBumpCenterRightSignal;
            irright = sensor_data->lightBumpFrontLeftSignal;
            lcd_printf("ir %d %d %d ", irleft,iromni,irright);

    }
        /*char received_char = uart_receive_nonblocking();
        manualDrive(received_char, sensor_data, sensor_data);


            if (received_char == 'Z' || received_char == 'z') {
                run_autonomous_mode = !run_autonomous_mode;
                if (run_autonomous_mode) {
                    lcd_printf("Autonomous Mode ON");
                    uart_sendStr("Autonomous Mode ACTIVATED.\n");
                    autonomous_mode_init();
                    oi_setWheels(0,0);
                }
                if (received_char == 'w'){

                    lcd_printf("Autonomous Mode OFF\nManual control.");
                    uart_sendStr("Autonomous Mode DEACTIVATED. Manual control enabled.\n");
                    oi_setWheels(0,0);
                }
                received_char = 0;
            }


        if (run_autonomous_mode) {
            autonomous_mode_step_controller(sensor_data, sensor_data);
            timer_waitMillis(150);

        } else {
            if (received_char != 0) {
                 manualDrive(received_char, sensor_data, sensor_data);
            }
        }

    }

    // oi_free(sensor_data);
    return;*/
}

/*
void manualDrive(char c, oi_t *sensor,  oi_t *self_oi_obj){
    if(c == 'w'){
       bump_forward(sensor, 40, self_oi_obj);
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
    else if (c == 'q'){ // Scan
        int num_obj_manual = cy_scan(0, 180, 3);
        putty_output(num_obj_manual);
        // IRDockSignal(sensor);
    }
    else if (c=='m'){
        play_nggyu(self_oi_obj);
    }
    else if (c=='n'){
        play_aty(self_oi_obj);
    }
    // Add any other manual commands here
}*/
