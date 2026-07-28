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
#include "uart-interrupt.h"
//Calibration for the wheels
const int left_Wheel = 100;
const int right_Wheel = 100;
const int square_Width = 500;

const int bump_reverse = 100;
const int bump_dodge = 300;

//Calibration for the turns
const double angle_calibration = 0.97;
void send_position(oi_t *sensor_data) ;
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
    send_position(sensor_data);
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
    send_position(sensor_data);

}

void bump_forward(oi_t *sensor_data, double distance_mm) {
    oi_update(sensor_data);
    double target_distance = sensor_data->distance + distance_mm;

    double sum = 0;
    
    while (sum < target_distance) {
        oi_setWheels(right_Wheel, left_Wheel);
        oi_update(sensor_data);
        sum+=sensor_data -> distance;
        if ((sensor_data->bumpLeft || sensor_data->bumpRight) & target_distance > 150) {
            oi_setWheels(0, 0);
            handle_collision_2(sensor_data, (target_distance - sum));
            sum = target_distance;
        }

        lcd_printf("%f", sum);
    }

    oi_setWheels(0, 0);
    send_position(sensor_data);
}

//This function takes the servo angle, and a ping reading,
//and uses trigonometry to calculate the angle for the turn centered on the middle of the bot,
//instead of from the servo head.
//Returns the correct distance to drive based on the trig.
double turn_To_Object(oi_t *sensor_data, double angle_one, double hypo){
    oi_update(sensor_data);
        double theta_one;
        char printer_string[100];

        if (angle_one <= 90) {
            theta_one = 90-angle_one;
        } else if (angle_one > 90) {
            theta_one = angle_one-90;
        }
        sprintf(printer_string, "\r\nTheta one angle: %.2f \r\n", theta_one);
        uart_sendStr(printer_string);//Send to PuTTy

        theta_one = theta_one * M_PI /180.0;

        sprintf(printer_string, "Theta one radian: %.2f \r\n", theta_one);
        uart_sendStr(printer_string);//Send to PuTTy

        double opposite = sin(theta_one) * hypo;

        sprintf(printer_string, "Opposite: %.2f \r\n", opposite);
        uart_sendStr(printer_string);//Send to PuTTy

        double adjacent = cos(theta_one) * hypo + 155;

        sprintf(printer_string, "Adjacent: %.2f \r\n", adjacent);
        uart_sendStr(printer_string);//Send to PuTTy

        double angle = atan(opposite/adjacent) * 180.0 / M_PI;
        sprintf(printer_string, "Final angle: %.2f \r\n", angle);
        uart_sendStr(printer_string);//Send to PuTTy

        double distanceto = sqrt(pow(opposite,2) + pow(adjacent,2));
        sprintf(printer_string, "Distance To: %.2f \r\n", distanceto);
        uart_sendStr(printer_string);//Send to PuTTy


        if (angle_one < 90) {
            turn_right(sensor_data, angle);
        } else if (angle_one > 90) {
            turn_left(sensor_data, angle);
        }

        return distanceto;
}


void move_backward(oi_t *sensor_data, double distance_mm) {
    double target_distance = sensor_data->distance - distance_mm;
    double sum=0;
    oi_setWheels(-right_Wheel, -left_Wheel);
    while (sum> target_distance) {
        oi_update(sensor_data);
        sum+=sensor_data->distance ;
    }
    send_position(sensor_data);
    oi_setWheels(0, 0);
}
void send_position(oi_t *sensor_data) {
    oi_update(sensor_data);
    // Current position of the robot (x, y coordinates)
    double x = 0.0;  // Initial position (can be calibrated)
    double y = 0.0;  // Initial position (can be calibrated)

    // Get the current angle and distance
    double angle = sensor_data->angle;  // in degrees
    double distance = sensor_data->distance;  // in mm

    // Update the position (basic model)
    x += distance * cos(angle * M_PI / 180.0);  // Convert angle to radians
    y += distance * sin(angle * M_PI / 180.0);  // Convert angle to radians

    // Send the position (sending x and y coordinates to a serial terminal or another function)
    char position_message[100];
    //lcd_printf("%f", angle);
    sprintf(position_message, "POS  %.2f %.2f %.2f \n", y, x,angle );
    uart_sendStr(position_message);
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

void handle_collision(oi_t *sensor_data) {

    oi_update(sensor_data);

    int rightbump;
    rightbump=sensor_data->bumpRight;

    int leftbump;
    leftbump=sensor_data->bumpLeft;

    move_backward(sensor_data, bump_reverse);
    if (rightbump == 1) {
        //lcd_printf("right was bumped!");
        turn_left(sensor_data, 90);
        move_forward(sensor_data, bump_dodge);
        turn_right(sensor_data, 90);
    } else if (leftbump == 1) {
        //lcd_printf("left was bumped!");
        turn_right(sensor_data, 90);
        move_forward(sensor_data, bump_dodge);
        turn_left(sensor_data, 90);
    } else if (rightbump == 1 && leftbump == 1) {
        //lcd_printf("Both were bumped!");
        turn_left(sensor_data, 90);
        move_forward(sensor_data, bump_dodge);
        turn_right(sensor_data, 90);
    } else{
        //lcd_printf("Nothing was bumped!");
    }
    rightbump = 0;
    leftbump = 0;
}

void handle_collision_2(oi_t *sensor_data, double distance_remaining) {

    oi_update(sensor_data);

    int rightbump;
    rightbump=sensor_data->bumpRight;

    int leftbump;
    leftbump=sensor_data->bumpLeft;

    char string_send[100];



    double trig_turn = 90-(atan(distance_remaining/bump_dodge)*180/M_PI);

    uart_sendStr("\n");
    uart_sendStr("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\r\n");
    sprintf(string_send, "Trig Turn: %.2f \r\n", trig_turn);
    uart_sendStr(string_send);
    uart_sendStr("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\r\n");
    uart_sendStr("\n");

    move_backward(sensor_data, bump_reverse);
    distance_remaining -= bump_reverse;
    if (rightbump == 1) {
        //lcd_printf("right was bumped!");
        turn_left(sensor_data, 90);
        move_forward(sensor_data, bump_dodge);
        turn_right(sensor_data, 90);
        turn_right(sensor_data, trig_turn);
    } else if (leftbump == 1) {
        //lcd_printf("left was bumped!");
        turn_right(sensor_data, 90);
        move_forward(sensor_data, bump_dodge);
        turn_left(sensor_data, 90);
        turn_left(sensor_data, trig_turn);
    }

    double new_distance = ping_Avg(90, 7);

    uart_sendStr("\n");
    uart_sendStr("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\r\n");
    sprintf(string_send, "New Distance: %.2f \r\n", new_distance);
    uart_sendStr(string_send);
    uart_sendStr("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\r\n");
    uart_sendStr("\n");


    bump_forward(sensor_data, new_distance-50);

    rightbump = 0;
    leftbump = 0;
}


