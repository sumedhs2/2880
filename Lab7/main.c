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
#include "cyBot_Scan.h"
#include "uart.h"
#include <stdio.h>
#include "movement.h"
#include <math.h>

const int Ping_Count = 3;
const int IR_Count = 1;
const int Scan_Width = 1;
const double safe_dist=15;

const int calibrate_sample = 2;
const int calibrate_offset = 100;
const int calibrate_zones = 10;

const int minimum_Width = 2.5;


const int avoidance_Offset = 100;

void sendString(const char *str);
void scanShit(cyBOT_Scan_t scan);
void findSmallest(cyBOT_Scan_t scan);
void detect_smallest_object(     cyBOT_Scan_t scan_data);
void moveToObject(oi_t *sensor_data, double angle, double distanceto);
void avoidObstacle(oi_t *sensor_data);
double ping_Avg(int angle, int amount);
int main (void) {


//Initialization
    timer_init();
    lcd_init();
    oi_t *sensor_data = oi_alloc();
    oi_init(sensor_data);
    cyBOT_init_Scan(0b111);
    uart_init();
    oi_uartInit();

//Servo Calibration
    //cyBOT_SERVO_cal();
    right_calibration_value=316750;
    left_calibration_value=1292750;

//Create Scan Struct
    cyBOT_Scan_t scan;
    char send[100];

   //oi_uartSendChar(143);
/*
   while(i!=0 ){
       oi_uartSendChar(143);
       if(iroi(sensor_data)==172){
           for(;i>=0;i--){
   }
    }
   }*/
//Scans for the smallest object
  detect_smallest_object(scan);
    //right_square(sensor_data);
    //move_forward(sensor_data, 500);
    //bump_forward(sensor_data, 910);
    while(1){
        //bump_forward(sensor_data, 910);
        while(1){
       //ir_Avg(90,5);
            detect_smallest_object(scan);

        }

    //prints a block of blank characters to separate the data

        return 0;
    }
}
    //Prints a string to UART
    void sendString(const char *str){
        while(*str!='\0'){
            uart_sendChar(*str); //goes byte by byte sending individual letters to the terminal
            str++;
        }
    }

    //Takes five ping readings and averages them
    double ping_Avg(int angle, int amount) {
        double sum = 0;
        char send[100];
        cyBOT_Scan_t scan_data;
        int i;
        for (i = 0; i < amount; i++) {
            cyBOT_Scan(angle, &scan_data);
            sum += scan_data.sound_dist;

        }
        //sprintf(send, "Ping of: %.2f \r\n", sum/amount);
       // sendString(send);

        return sum / amount;
    }

    //Takes 5 IR readings and averages them
    double ir_Avg(int angle, int amount) {
        double sum = 0;
        char send[100];
        cyBOT_Scan_t scan_data;
        int i;
        for (i = 0; i < amount; i++) {
            cyBOT_Scan(angle, &scan_data);
            sum += scan_data.IR_raw_val;
        }
        //sprintf(send, "Ping of: %.2f \r\n", sum/amount);
       //    sendString(send);
        return sum / amount;
    }

    double IR_Calibrator(int zones, int offset, int amount){
        double calibrator;
        double calisum = 0;

        char send[100];
        int angle;
        //double IR_Readings[360/Scan_Width];

        for (angle = 0; angle < zones; angle += 1){
            calisum += ir_Avg(angle*180/(zones-1), amount);
        }

        calibrator = (calisum/zones) + offset;
        //sendString("\n");
       // sendString("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\r\n");
       // sprintf(send, "Calibrated to: %.2f \r\n", calibrator);
       // sendString(send);
        //sendString("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\r\n");
       // sendString("\n");
        return calibrator;
    }

    //Primary code for lab 3
    //Takes a wide swing of IR scans to get a "background reading"
    //Swings full width, and marks spikes in the reading that are above the calibrated IR value.
    void detect_smallest_object(cyBOT_Scan_t scan_data) {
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
            //cyBOT_Scan(angle, &scan_data);      //Empty scan?

            irsmooth1 = ir_Avg(angle, IR_Count); //Take 5 IR readings

            sprintf(ir, "IR: %.2f V Angle: %d \r\n", irsmooth1, angle);


            //sendString(ir);//Send to PuTTy
            lcd_printf(ir);//Send to LCD


    //Yes object present
            //if (irsmooth1 > calibrator) {
            //if (irsmooth1 > calibrator && irsmooth2 > calibrator) {
            if (irsmooth1 >calibrator && irsmooth2>calibrator && irsmooth3 > calibrator){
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
                sprintf(buffer, "ANGLE %d DIST %.2f WIDTH %.2f\n", (start_angle + end_angle)/2, targetdist / 10.0, width);
                        sendString(buffer);  // Send detected object data to UART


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
         if (irsmooth1 <= calibrator) {
            //    sprintf(buffer, sizeof(buffer), "ANGLE %d DIST %.2f WIDTH 0\n", angle, scan_data.sound_dist / 100.0);
               // sendString(buffer);  // Send background data to UART
            }
            //Shuffle the IR measurements
            irsmooth4 = irsmooth3;
            irsmooth3 = irsmooth2;
            irsmooth2 = irsmooth1;
        }

    //Drive to smallest object
        if (min_angle != -1) { //If min_angle was set
           // sprintf(buffer, sizeof(buffer), "Smallest object at %d degrees, width: %.2f cm, distance: %.2f cm\n", min_angle, min_width, min_distance);
          //  sendString(buffer);  // Send the smallest object info to UART
           // cyBOT_Scan(90, NULL);
           // moveToObject(sensor_data, min_angle, min_distance*10); //call move to using
            sendString("END\n");
            moveToObject(sensor_data, min_angle, min_distance*10); //call move to using
        } else {
            sendString("No object detected within 100cm range.\n");
        }


    }

    void moveToObject(oi_t *sensor_data, double angle_one, double hypo) {

        double distanceto = 0;
        distanceto = turn_To_Object(sensor_data, angle_one, hypo);

        bump_forward(sensor_data, distanceto-90);

        oi_free(sensor_data);
    }

    void avoidObstacle(oi_t *sensor_data){
        oi_update(sensor_data);

        int rightbump;
        rightbump=sensor_data->bumpRight;

        int leftbump;
        leftbump=sensor_data->bumpLeft;

        move_backward(sensor_data,150);
        if(rightbump){
            turn_left(sensor_data,90);
            move_forward(sensor_data,150);
            turn_right(sensor_data,90);
            move_forward(sensor_data,300);
            turn_right(sensor_data,90);
            move_forward(sensor_data,150);
            turn_left(sensor_data,90);

        }else if(leftbump){
            turn_right(sensor_data,90);
            move_forward(sensor_data,150);
            turn_left(sensor_data,90);
            move_forward(sensor_data,300);
            turn_left(sensor_data,90);
            move_forward(sensor_data,150);
            turn_right(sensor_data,90);
        }
    }
       void iroi(oi_t *sensor_data){
            oi_update(sensor_data);
            int irleft;
            int irright;
            int omni;
            irleft = sensor_data->lightBumpCenterLeftSignal;
            irright = sensor_data->virtualWall;
            omni= sensor_data->infraredCharOmni;
            lcd_printf("ir val:%d , %d, %d ", irleft, irright, omni );
            char send[100];
            sprintf(send," ir val:%d , %d, %d ", irleft, irright, omni);
            sendString(send);
            sendString("\r\n");
            return omni;
        }



