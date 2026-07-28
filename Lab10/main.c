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
//#include <stdint.h>
//#include <string.h>
//#include <stdlib.h>
//#include <stdbool.h>
//#include <math.h>
#include "Timer.h"
#include <inc/tm4c123gh6pm.h>
#include "lcd.h"
//#include "open_interface.h"
//#include "movement.h"
//#include "cyBot_Scan.h"
#include "button.h"
//#include "uart.h"
#include "uart-interrupt.h"
#include "driverlib/interrupt.h"
//#include "ADC.h"
#include "ping.h"
#include "servo.h"

void main (void) {

    timer_init();
    uart_interrupt_init();
    button_init();
    lcd_init();
    //ADC_init();
    //ping_init();
    //cyBOT_init_Scan(0b0111);
    servo_init();




    //oi_t *sensor_data = oi_alloc(); // do this only once at the start of main
    //oi_init(sensor_data);

    char stringData;
    char prev = '\0';
    //cyBOT_Scan_t scan;

    double IRDist = 0;
    int counter = 0;
    float pingDist = 0;
    int overflowCounter = 0;


    //servo_cal();
    //servo_cal();
    while(1){
        button_move();
    }

}

  /*  void autoDrive(oi_t *sensor_data, cyBOT_Scan_t scan){
      smallObjectDetect(scan);
      if(smolObjDir <= 90){
          turn_right(sensor_data, smolObjDir);
      } else if(smolObjDir > 90){
          turn_left(sensor_data, smolObjDir);
      }

       move_around_obstacle(sensor_data, smolObjDist);
    }*/







