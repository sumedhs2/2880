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
#include "ADC.h"
#include "ping.h"
#include "servo.h"
#include "button.h"

const int Ping_Count = 6;
const int IR_Count = 100;
const int Scan_Width = 1;
const double safe_dist=15;

const int calibrate_sample = 3;
const int calibrate_offset = 100;
const int calibrate_zones = 10;

const int minimum_Width = 3.0;


const int avoidance_Offset = 100;

const double bump_forward_offset = 50;

void detect_smallest_object();
void moveToObject(oi_t *sensor_data, double angle, double distanceto);
void manualDrive(char c, char p, oi_t *sensor);
void main (void) {


//Initialization
    timer_init();
    uart_interrupt_init();
    button_init();
    lcd_init();
    oi_t *sensor_data = oi_alloc();
    oi_init(sensor_data);
    ADC_init();
    ping_init();
    servo_init();

//Drive Calibration
    //right_square(sensor_data);
    char stringData;
    char prev = '\0';
//Scans for the smallest object
    //detect_smallest_object();
    //servo_cal();
    //ir_Calibrator(10, 10, 20);
    //servo_move(20);
   // double tester =ping_Avg(90,15);
   // lcd_printf("Test dist %f",tester);
    while(1){
        stringData = uart_receive_nonblocking();
        prev = stringData;
        lcd_printf("String: %c\n\r", stringData);
        switch(stringData){
                        case 'r':
                            detect_smallest_object();
                            break;
                        default:
                            manualDrive(stringData, prev, sensor_data);
                            break;

        }
    }

    //oi_free(sensor_data); // do this once at the end of main
    return;
}

void manualDrive(char c, char p, oi_t *sensor){

    if(c == 'w'){
        move_forward(sensor, 40);
        oi_setWheels(0,0);
    }
    else if(c == 's'){
        move_backward(sensor, 40);
    }
    else if(c == 'a'){
        turn_left(sensor, 10);
    }
    else if(c == 'd'){
        turn_right(sensor, 10);
    }
}
void detect_smallest_object() {
    oi_t *sensor_data = oi_alloc();
    oi_init(sensor_data);

    double targetdist;
    double target_angle;
    double min_width = 9999;
    int min_angle = -1;
    int start_angle = -1, end_angle = -1;
    int min_distance = -1;
    char buffer[50];
    int angle;
    double irsmooth1=0;
    double irsmooth2=0;
    double irsmooth3=0;
    double irsmooth4=0;
    double width;

    double calibrator;

    char ir[100];


    calibrator = ir_Calibrator(calibrate_zones, calibrate_offset, calibrate_sample);


    //from 0 to 180, every Scan_Width
    for (angle = 0; angle <= 180; angle += Scan_Width) {

        irsmooth1 = ir_Avg(angle, IR_Count); //Take 5 IR readings
        timer_waitMillis(10);
        sprintf(ir, "IR: %.2f V Angle: %d \r\n", irsmooth1, angle);


        uart_sendStr(ir);//Send to PuTTy
        //lcd_printf(ir);//Send to LCD


        //Yes object present
        if (irsmooth1 > calibrator && irsmooth2 > calibrator && irsmooth3>calibrator ) {
            uart_sendStr("IR Greater \r\n");
            if (start_angle == -1){start_angle = angle;}
            end_angle = angle;          //keep updating end angle to the current angle
        }
        //No object present
        else {
            uart_sendStr("IR Lesser \r\n");
        //Object was previously present
            if (start_angle != -1) {
                target_angle = (start_angle + end_angle)/2; //point to the center of the object
                targetdist = ping_Avg(target_angle, Ping_Count); //Take pings of the center of the object
                double theta = (end_angle - start_angle) * (3.14159 / 180.0); //convert angle of object to radians
                width = 2 * targetdist * tan(theta / 2); //calculate width of the object
                if(width >= minimum_Width){
                 //   uart_sendStr("\n");
                 //   uart_sendStr("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\r\n");

                 //   sprintf(ir, "Target Angle: %.0f Degrees \r\n", target_angle);
                  //  uart_sendStr(ir);//Send to PuTTy
                  //  sprintf(ir, "Width: %.2f cm \r\n", width);
                    sprintf(buffer, "ANGLE %d DIST %.2f WIDTH %.2f\n", (start_angle + end_angle)/2, targetdist / 10.0, width);

                    uart_sendStr(buffer);//Send to PuTTy

                 //   uart_sendStr("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\r\n");
                //    uart_sendStr("\n");


                if (width < min_width && width >= minimum_Width) { //If the new width was smaller than the previous
                    min_width = width; //store it as min_width
                    min_angle = target_angle; //store its heading in min_angle
                    min_distance = targetdist;
                }
               }
                //start looking for next edge
                start_angle = -1;
            }
         //Else do nothing
        }
        //Shuffle the IR measurements
        irsmooth4 = irsmooth3;
        irsmooth3 = irsmooth2;
        irsmooth2 = irsmooth1;
    }
    //Drive to smallest object
    if (min_angle != -1) { //If min_angle was set
       // sprintf(buffer, "Smallest object at %d degrees, width: %.2f cm, distance: %.2f cm\n", min_angle, min_width, targetdist);
        uart_sendStr("END\n"); //print info to putty
        //cyBOT_Scan(90, NULL);
        //moveToObject(sensor_data, min_angle, min_distance*10); //call move to using
    } else {
        uart_sendStr("No object detected within 100cm range.\n");
    }
}


