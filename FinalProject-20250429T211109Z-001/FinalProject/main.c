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
#include "open_interface.h"
#include "movement.h"
#include <stdio.h>
#include "movement.h"
#include "uart-interrupt.h"
#include <math.h>
#include "ADC.h"
#include "ping.h"
#include "servo.h"

const int Ping_Count = 3;
const int IR_Count = 1;
const int Scan_Width = 1;
const double safe_dist=15;

const int calibrate_sample = 2;
const int calibrate_offset = 100;
const int calibrate_zones = 10;

const int minimum_Width = 3.5;


const int avoidance_Offset = 100;

const double bump_forward_offset = 50;

void uart_sendStrData(char setChar);
//void scanShit(cyBOT_Scan_t scan);
//void findSmallest(cyBOT_Scan_t scan);
//void detect_smallest_object(     cyBOT_Scan_t scan_data);
//void moveToObject(oi_t *sensor_data, double angle, double distanceto);
//int checkCliff(oi_t *sensor);
//void manualDrive(char c, char p, oi_t *sensor);
//void cyScan(cyBOT_Scan_t scan); //TODO fix bc can't have cyBOT_Scan_t

void main (void) {


//Initialization
    timer_init();
    lcd_init();
    oi_t *sensor_data = oi_alloc();
    oi_init(sensor_data);
    ping_init();
    ADC_init();
    servo_init();
//    cyBOT_init_Scan(0b111);
    uart_interrupt_init();

//Servo Calibration
 //   cyBOT_SERVO_cal();
//    right_calibration_value=301000;
//    left_calibration_value=1246000;

    //holds a char taken from putty
    char stringData;
    char prev = '\0';
    char buffer[100];

//Drive Calibration
    //right_square(sensor_data);

//Scans for the smallest object
    detect_smallest_object();

//prints a block of blank characters to separate the data
  //  uart_sendStr("\r\n\r\n\r\n\r\n\r\n\r\n");

   // int check = checkCliff(sensor_data);
    int left = sensor_data -> cliffLeftSignal;
    int frontLeft = sensor_data -> cliffFrontLeftSignal;
    int frontRight = sensor_data -> cliffRightSignal;
    int right = sensor_data -> cliffRightSignal;

    do{

        /*cliffLeft
        cliffFrontLeft
        cliffFrontRight
        cliffRight*/


           stringData = uart_receive_nonblocking();
           prev = stringData;
           lcd_printf("String: %c\n\r", stringData);

         //  move_forward(sensor_data, 1000);
          if(stringData == 'm'){
           //   move_forward(sensor_data, 1000);
         //     cyScan(scan);
          }
          if(stringData == 'l'){
             // smallObjectDetect(scan);
          } if(stringData == 'b'){
             // autoDrive(sensor_data, scan);

              if(stringData == 't'){
             //     manualDrive(stringData, prev, sensor_data);
              }
          }
       } while(stringData != 'x');

       oi_free(sensor_data); // do this once at the end of main

       return;

       //Function for sending a char to putty;
      // uart_sendStr(const char *data)

       //How to send string
       snprintf(buffer, "\nData: %c\n\r", stringData);
       uart_sendStr(buffer);
}

//TODO need to make struct for scan
/*
 * typedef struct {
    float angle;            // Angle at which the reading was taken
    float ping_distance;    // Distance measured by the ping sensor (cm)
    float ir_distance;      // Distance measured by the IR sensor (cm)
    int object_detected;    // Boolean: 1 if object is detected, 0 otherwise
    int timestamp_ms;       // Time the scan was taken (milliseconds since start)
} MyScan_t;
 *
 *
 *
MyScan_t scan;
scan.angle = 90.0;
scan.ping_distance = read_ping();  // Replace with your actual ping read function
scan.ir_distance = read_ir();      // Replace with your actual IR read function
scan.object_detected = (scan.ping_distance < 80 && scan.ir_distance < 80); // Example logic
scan.timestamp_ms = get_time();    // Replace with your time function
*/

void uart_sendStrData(char setChar){

    char stringData[100];

    if(setChar!='\0'){
      sprintf(stringData, "Got an %c \r\n", setChar);
      lcd_printf("%s", stringData);
      uart_sendStr(stringData);
    }
}

/*int checkCliff(oi_t *sensor){
    oi_update(sensor);

    int cliffStat = 0;
    if(sensor->cliffLeft){
        cliffStat = 1;
    } else if(sensor->cliffFrontLeft){
        cliffStat = 2;
    } else if(sensor->cliffFrontRight){
        cliffStat = 3;
    } else if(sensor->cliffRight){
        cliffStat = 4;
    } else {
        cliffStat = 0;
    }

    lcd_printf("Cliff: %d", cliffStat);
    return cliffStat;
}*/

void manualDrive(char c, char p, oi_t *sensor){

    if(c == 'w'){
        move_forward(sensor, 40);
    }
    else if(c == 's'){
        move_backward(sensor, 40);
    }
    else if(c == 'a'){
        if(p != c){
            if(p == '3'){
                turn_left(sensor, 30);
                move_forward(sensor, 40);
            }
            else{
                turn_left(sensor, 90);
                move_forward(sensor, 40);
            }
        }
        else{
            move_forward(sensor, 40);
        }
    }
    else if(c == 'd'){
        if(p != c){
            if (p == '3'){
                turn_right(sensor, 30);
                move_forward(sensor, 40);
            }
            else{
                turn_right(sensor, 90);
                move_forward(sensor, 40);
            }
        }
        else{
            move_forward(sensor, 40);
        }
    }
    else if (c == 'q'){
        p = '\0';
    }
}

/*void cyScan(cyBOT_Scan_t scan){ //TODO fix bc can't have cyBOT_Scan_t
    int angle;

    for(angle=0; angle<=180; angle+=2){
        servo_move(angle, &scan);
        timer_waitMillis(25);
        if(angle==90){
            timer_waitMillis(1000);
        }
        char buffer[100];
        lcd_printf("%d", angle);
        sprintf(buffer,"Angle: %d , PING Distance %.3f \r\n", angle, scan.sound_dist );
        uart_sendStr(buffer);
    }
}*/

//Primary code for lab 3
//Takes a wide swing of IR scans to get a "background reading"
//Swings full width, and marks spikes in the reading that are above the calibrated IR value.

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


    calibrator = IR_Calibrator(calibrate_zones, calibrate_offset, calibrate_sample);

    //from 0 to 180, every Scan_Width
    for (angle = 0; angle <= 180; angle += Scan_Width) {

        irsmooth1 = ir_Avg(angle, IR_Count); //Take 5 IR readings

        sprintf(ir, "IR: %.2f V Angle: %d \r\n", irsmooth1, angle);


        uart_sendStr(ir);//Send to PuTTy
        lcd_printf(ir);//Send to LCD


        //Yes object present
        //if (irsmooth1 > calibrator) {
        if (irsmooth1 > calibrator && irsmooth2 > calibrator) {
        //if (irsmooth1 >calibrator && irsmooth2>calibrator && irsmooth3 > calibrator){
        //if (irsmooth1 >calibrator && irsmooth2>calibrator && irsmooth3 > calibrator && irsmooth4 > calibrator) {
            if (start_angle == -1) {start_angle = angle;}
            end_angle = angle;          //keep updating end angle to the current angle
        }
        //No object present
        else {
        //Object was previously present
            if (start_angle != -1) {
                target_angle = (start_angle + end_angle)/2; //point to the center of the object
                targetdist = ping_Avg(target_angle, Ping_Count); //Take pings of the center of the object
                double theta = (end_angle - start_angle) * (3.14159 / 180.0); //convert angle of object to radians
                width = 2 * targetdist * tan(theta / 2); //calculate width of the object
                if(width >= minimum_Width){
                    uart_sendStr("\n");
                    uart_sendStr("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\r\n");

                    sprintf(ir, "Target Angle: %.0f Degrees \r\n", target_angle);
                    uart_sendStr(ir);//Send to PuTTy
                    sprintf(ir, "Width: %.2f cm \r\n", width);
                    uart_sendStr(ir);//Send to PuTTy

                    uart_sendStr("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\r\n");
                    uart_sendStr("\n");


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
        sprintf(buffer, "Smallest object at %d degrees, width: %.2f cm, distance: %.2f cm\n", min_angle, min_width, targetdist);
        uart_sendStr(buffer); //print info to putty
        //cyBOT_Scan(90, NULL);
        moveToObject(sensor_data, min_angle, min_distance*10); //call move to using
    } else {
        uart_sendStr("No object detected within 100cm range.\n");
    }


}


void moveToObject(oi_t *sensor_data, double angle_one, double hypo) {

    double distanceto = 0;
    
    distanceto = turn_To_Object(sensor_data, angle_one, hypo);

//    bump_forward(sensor_data, distanceto - bump_forward_offset);

    oi_free(sensor_data);
}

