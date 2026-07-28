/*
 * movement.c
 *
 *  Created on: Feb 7, 2025
 *      Author: blanef
 */

#include <stdio.h>
#include "open_interface.h"
#include "Timer.h"
#include "lcd.h"
#include "cyBot_Scan.h"

//Calibration for the wheels
const int left_Wheel = 100;
const int right_Wheel = 115;
const int square_Width = 500;

const int bump_reverse = 100;
const int bump_dodge = 100;

//Calibration for the turns
const double angle_calibration = 0.92;
void handle_collision(oi_t *sensor_data, int target_angle);

void turn_right(oi_t *sensor_data, double degrees) {
    degrees = degrees*angle_calibration;
    double sum=0;
    double target_angle = sensor_data->angle - degrees;
    oi_setWheels(-right_Wheel, left_Wheel);
    while (sum > target_angle) {
        oi_update(sensor_data);
        sum+=sensor_data -> angle;
    }
    oi_setWheels(0, 0);
}

void turn_left(oi_t *sensor_data, double degrees) {
    degrees = degrees*angle_calibration;
    double target_angle = sensor_data->angle + degrees;
    double sum=0;
    oi_setWheels(right_Wheel, -left_Wheel);
    while (sum < target_angle) {
        oi_update(sensor_data);
        sum+=sensor_data -> angle;
    }
    oi_setWheels(0, 0);
}

void move_forward(oi_t *sensor_data, double distance_mm) {

   double target_distance = sensor_data->distance + distance_mm;
   oi_setWheels(right_Wheel, left_Wheel);
   double sum=0;
   while (sum < target_distance) {
       oi_update(sensor_data);
       sum+=sensor_data -> distance;
 }
    oi_setWheels(0, 0);

}

void bump_forward(oi_t *sensor_data, double distance_mm, int angle) {
    oi_update(sensor_data);
    double target_distance = sensor_data->distance + distance_mm;

    double sum = 0;
    
    while (sum < target_distance) {
        oi_setWheels(right_Wheel, left_Wheel);
        oi_update(sensor_data);
        sum+=sensor_data -> distance;
        if (sensor_data->bumpLeft || sensor_data->bumpRight) {
            oi_setWheels(0, 0);
            handle_collision(sensor_data,angle);
            sum-=bump_reverse;
        }

        lcd_printf("%f", sum);
    }
    oi_setWheels(0, 0);
}

void move_backward(oi_t *sensor_data, double distance_mm) {
    double target_distance = sensor_data->distance - distance_mm;
    double sum=0;
    oi_setWheels(-right_Wheel, -left_Wheel);
    while (sum> target_distance) {
        oi_update(sensor_data);
        sum+=sensor_data->distance ;
    }
    oi_setWheels(0, 0);
}

void right_square(oi_t *sensor_data){
    oi_update(sensor_data);

    move_forward(sensor_data, square_Width);
    turn_right(sensor_data, 90);
    move_forward(sensor_data, square_Width);
    turn_right(sensor_data, 90);
    move_forward(sensor_data, square_Width);
    turn_right(sensor_data, 90);
    move_forward(sensor_data, square_Width);
    turn_right(sensor_data, 90);
}

void left_square(oi_t *sensor_data){
    oi_update(sensor_data);

    move_forward(sensor_data, square_Width);
    turn_left(sensor_data, 90);
    move_forward(sensor_data, square_Width);
    turn_left(sensor_data, 90);
    move_forward(sensor_data, square_Width);
    turn_left(sensor_data, 90);
    move_forward(sensor_data, square_Width);
    turn_left(sensor_data, 90);
}
double ping_normal(void) {
    double sum = 0;

    cyBOT_Scan_t scan_data;
    int i;
    int angle=85;
    for (i = 0; i < 10; i++) {
        cyBOT_Scan(angle++, &scan_data);
        sum += scan_data.sound_dist;

    }


    return sum / i;
}

void handle_collision(oi_t *sensor_data, int target_angle) {

    oi_update(sensor_data);
    cyBOT_Scan_t scan_data;
    int rightbump;
    rightbump=sensor_data->bumpRight;
    double targetdist=0;
    int leftbump;
    leftbump=sensor_data->bumpLeft;
    targetdist = ping_normal();
    move_backward(sensor_data, 300);
    if (rightbump == 1) {
        //lcd_printf("right was bumped!");

        turn_left(sensor_data, 90-target_angle);
        move_forward(sensor_data, 1100);
        turn_right(sensor_data, 90);
        move_forward(sensor_data, 1000);
        turn_right(sensor_data, 90);
        move_forward(sensor_data, 1100);
        turn_right(sensor_data, 90);
        move_forward(sensor_data, 300);
        int usle=scan_data.sound_dist;
        while(usle<targetdist){
            move_forward(sensor_data,usle);
            usle+=3;

        }
        detect_smallest_object( scan_data);

    } else if (leftbump == 1) {
        //lcd_printf("left was bumped!");
        turn_right(sensor_data, target_angle);
         move_forward(sensor_data, 1100);
         turn_left(sensor_data, 90);
         move_forward(sensor_data, 1000);
         turn_left(sensor_data, 90);
         move_forward(sensor_data, 1100);
         turn_left(sensor_data, 90);
         move_forward(sensor_data, 300);
         int usle=scan_data.sound_dist;
         while(usle<targetdist){
             move_forward(sensor_data,usle);
             usle+=3;

         }
         detect_smallest_object( scan_data);
    } else if (rightbump == 1 && leftbump == 1) {
        //lcd_printf("Both were bumped!");
        turn_left(sensor_data, 90);
        move_forward(sensor_data, 150);
        turn_right(sensor_data, 90);
        move_forward(sensor_data, 150);
        turn_left(sensor_data, 90);
    }




    // Realign to the original heading
    double current_angle = sensor_data->angle;
    double correction_angle = target_angle - current_angle;
    if (correction_angle > 0) {
        turn_left(sensor_data, correction_angle);
    } else {
        turn_right(sensor_data, -correction_angle);
    }
    rightbump = 0;
    leftbump = 0;


}


