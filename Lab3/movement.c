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

void turn_right(oi_t *sensor_data, double degrees) {
    degrees = degrees*0.90;
    double sum=0;
    double target_angle = sensor_data->angle - degrees;
    oi_setWheels(-100, 100);
    while (sum > target_angle) {
        oi_update(sensor_data);
        sum+=sensor_data -> angle;
    }
    oi_setWheels(0, 0);
}

void turn_left(oi_t *sensor_data, double degrees) {
    degrees = degrees*0.90;
    double target_angle = sensor_data->angle + degrees;
    double sum=0;
    oi_setWheels(100, -100);
    while (sum < target_angle) {
        oi_update(sensor_data);
        sum+=sensor_data -> angle;
    }
    oi_setWheels(0, 0);
}

void move_forward(oi_t *sensor_data, double distance_mm) {

   double target_distance = sensor_data->distance + distance_mm;
   oi_setWheels(100, 100);
   double sum=0;
   while (sum < target_distance) {
       oi_update(sensor_data);
       sum+=sensor_data -> distance;
 }
    oi_setWheels(0, 0);

}

void move_backward(oi_t *sensor_data, double distance_mm) {
    double target_distance = sensor_data->distance - distance_mm;
    double sum=0;
    oi_setWheels(-100, -100);
    while (sum> target_distance) {
        oi_update(sensor_data);
        sum+=sensor_data->distance ;
    }
    oi_setWheels(0, 0);
}

void handle_collision(oi_t *sensor_data) {

    oi_update(sensor_data);

    int rightbump;
    rightbump=sensor_data->bumpRight;

    int leftbump;
    leftbump=sensor_data->bumpLeft;

    move_backward(sensor_data, 150);
    if (rightbump == 1) {
        //lcd_printf("right was bumped!");
        turn_left(sensor_data, 90);
        move_forward(sensor_data, 250);
        turn_right(sensor_data, 90);
    } else if (leftbump == 1) {
        //lcd_printf("left was bumped!");
        turn_right(sensor_data, 90);
        move_forward(sensor_data, 250);
        turn_left(sensor_data, 90);
    } else if (rightbump == 1 && leftbump == 1) {
        //lcd_printf("Both were bumped!");
        turn_left(sensor_data, 90);
        move_forward(sensor_data, 250);
        turn_right(sensor_data, 90);
    } else{
        //lcd_printf("Nothing was bumped!");
    }
    rightbump = 0;
    leftbump = 0;
}


