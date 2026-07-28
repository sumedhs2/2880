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
#include "cyBot_uart.h"
#include <stdio.h>
#include "movement.h"
#include <math.h>

#define ZONE_COUNT 18
#define SAMPLES_PER_ZONE 4
#define ERROR_MARGIN 0.15 

void sendString(const char *str);
void scanShit(cyBOT_Scan_t scan);
void findSmallest(cyBOT_Scan_t scan);
void detect_smallest_object(     cyBOT_Scan_t scan_data);
void moveToObject(oi_t *sensor_data, double angle, double distanceto);
int main (void) {

    cyBOT_init_Scan(0b111);
    timer_init();
           lcd_init();
    right_calibration_value=248500;
    left_calibration_value=1177750;

          cyBot_uart_init();
          cyBOT_Scan_t scan;
    //cyBOT_SERVO_cal();
          int angle=0;
          cyBOT_Scan(angle,&scan);

          //scanShit(scan);
        detect_smallest_object2(scan);
          sendString("\r\n\r\n\r\n\r\n\r\n\r\n");




    return 0;
}

void scanShit(cyBOT_Scan_t scan){
    int angle;
    for(angle=0; angle<=180;angle+=2){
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
void printChar(){


           char send[100];
           char ch= cyBot_getByte();
           if(ch!='\0'){
           sprintf(send, "Got an %c \r\n", ch);
           sendString(send);
           }

}
void sendString(const char *str){
    while(*str!='\0'){
        cyBot_sendByte(*str);
        str++;
    }
}
double smoother1(int angle){
    double sum=0;
    cyBOT_Scan_t scan_data;
    int i;
    for(i =0; i<5;i++){
        cyBOT_Scan(angle,&scan_data);
        sum+=scan_data.sound_dist;
    }
    return sum/5;
}
double smoother2(int angle){
    double sum=0;
    cyBOT_Scan_t scan_data;
    int i;
    for(i =0; i<5;i++){
        cyBOT_Scan(angle,&scan_data);
        sum+=scan_data.IR_raw_val;
    }
    return sum/5;
}

    void detect_smallest_object(cyBOT_Scan_t scan_data) {
        oi_t *sensor_data = oi_alloc();
          oi_init(sensor_data);
          double targetdist;
        double min_width = 9999;
        int min_angle = -1;
        int start_angle = -1, end_angle = -1;
        double start_distance = 0, end_distance = 0;
        char buffer[50];
        int angle;

        char send[100];
        char ir[100];
        for ( angle= 0; angle <= 180; angle += 2) {

            cyBOT_Scan(angle, &scan_data);
            double smooth=scan_data.sound_dist;
           // sprintf(send, "%f mm \r\n", smooth);
           // sendString(send);

             double irsmooth=smoother2(angle);
             sprintf(ir, "IR value %f V \r\n", irsmooth);
                          sendString(ir);
            if (irsmooth>915 ){
                if (start_angle == -1) {
                    start_angle = angle;
                    start_distance = smooth;
                }
                end_angle = angle;
                end_distance = smooth;
            } else {
                if (start_angle != -1) {

                    double avg_distance = (start_distance + end_distance) / 2;
                    targetdist=avg_distance;
                    double theta = (end_angle - start_angle) * (3.14159 / 180.0);
                    double width = 2 * avg_distance * tan(theta / 2);


                    if (width < min_width) {
                        min_width = width;
                        min_angle = (start_angle + end_angle) / 2;
                    }


                    start_angle = -1;
                }
            }
    ;



        }




        if (start_angle != -1) {
            double avg_distance = (start_distance + end_distance) / 2;
            double theta = (end_angle - start_angle) * (3.14159 / 180.0);
            double width = 2 * avg_distance * tan(theta / 2);
            targetdist=avg_distance;
            if (width < min_width) {
                min_width = width;
                min_angle = (start_angle + end_angle) / 2;

            }
        }


        if (min_angle != -1) {
            sprintf(buffer, "Smallest object at %d degrees, width: %.2f cm, distance: %.2f cm\n", min_angle, min_width, targetdist);


       sendString(buffer);
            cyBOT_Scan(min_angle, NULL);
            moveToObject(sensor_data, min_angle, targetdist);
        } else {
         sendString("No object detected within 100cm range.\n");

        }
    }


void moveToObject(oi_t *sensor_data, double angle, double distanceto){
    oi_update(sensor_data);
    double target_distance = (distanceto*10)-10;
        double total_distance = 0;
    if(angle<90){
        turn_right(sensor_data, 90-angle );

    }
    else if(angle>90){
        turn_left(sensor_data, angle-90);

    }
    while (total_distance < target_distance) {
              oi_setWheels(100, 100);
              oi_update(sensor_data);
              total_distance += sensor_data->distance;
    }
    oi_setWheels(0, 0);
        oi_free(sensor_data);


}


void detect_smallest_object2() {
    oi_t *sensor_data = oi_alloc();
    oi_init(sensor_data);
    cyBOT_Scan_t scan_data;
    
    double distance_zones[ZONE_COUNT][SAMPLES_PER_ZONE];
    double ir_zones[ZONE_COUNT][SAMPLES_PER_ZONE];
    int zone_index = 0, sample_index = 0;
    int start_angle = -1, end_angle = -1;
    int i;
    int angle;
    for (angle = 0; angle <= 180; angle += 10) {
        for (i = 0; i < SAMPLES_PER_ZONE; i++) {
            cyBOT_Scan(angle, &scan_data);
            distance_zones[zone_index][i] = smoother1(angle);
            ir_zones[zone_index][i] = smoother2(angle);

        }
        zone_index++;
    }
    
    double min_anti_mode = 9999;
    int min_angle = -1;
    double target_dist = 0;
    
    for (i = 0; i < ZONE_COUNT; i++) {
        int anti_mode_distance = find_anti_mode(distance_zones[i], SAMPLES_PER_ZONE, ERROR_MARGIN);
        int anti_mode_ir = find_anti_mode(ir_zones[i], SAMPLES_PER_ZONE, ERROR_MARGIN);
        int mode_ir= findMode(distance_zones[i], SAMPLES_PER_ZONE);
        if(anti_mode_ir > mode_ir){
            if (start_angle == -1) {
                                start_angle = angle;

                            }
                            end_angle = angle;

        }
        double theta = (end_angle - start_angle) * (3.14159 / 180.0);
        double baseline = 1000; 
        double object_size = fabs(2*(baseline - anti_mode_distance)*tan(theta / 2)	);
        
        if (object_size < min_anti_mode) {
            min_anti_mode = object_size;
            min_angle = i * 10 + 5; 
            target_dist = anti_mode_distance;
        }
    }
    
    if (min_angle != -1) {
        char buffer[100];
        sprintf(buffer, "Object at %d degrees, distance: %.2f cm\n", min_angle, target_dist);
        sendString(buffer);
        moveToObject(sensor_data, min_angle, target_dist);
    } else {
        sendString("No object detected within range.\n");
    }
    oi_free(sensor_data);
}

int find_anti_mode(double values[], int size, double error_margin) {
    int freq[100] = {0};
    int i;
    for (i = 0; i < size; i++) {
        freq[(int)values[i]]++;
    }
    int min_freq = size;
    int anti_mode_val = -1;
    for (i = 0; i < 100; i++) {
        if (freq[i] > 0 && freq[i] < min_freq) {
            min_freq = freq[i];
            anti_mode_val = i;
        }
    }
    
    double lower_bound = anti_mode_val * (1 - error_margin);
    double upper_bound = anti_mode_val * (1 + error_margin);
    
    for ( i = 0; i < size; i++) {
        if (values[i] >= lower_bound && values[i] <= upper_bound) {
            return values[i];
        }
    }
    return anti_mode_val;
}
int findMode(double arr[], int size) {
    if (size <= 0) {
        return 0; // Return 0 if the array is empty or invalid
    }

    int counts[size];
    int i;
    int j;
    for (i = 0; i < size; i++) {
        counts[i] = 0; // Initialize counts to 0
    }

    for ( i = 0; i < size; i++) {
        for (j = 0; j < size; j++) {
            if (arr[i] == arr[j]) {
                counts[i]++; // Increment count for matching elements
            }
        }
    }

    int maxCount = 0;
    int mode = arr[0];
    for ( i = 0; i < size; i++) {
        if (counts[i] > maxCount) {
            maxCount = counts[i];
            mode = arr[i];
        }
    }
    return mode;
}
