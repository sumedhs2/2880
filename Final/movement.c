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
#include <math.h>
#include <string.h>
#include "movement.h"
#include "uart-interrupt.h"
#include <stdbool.h>
// Global Pose Variables
double robot_global_x = 0.0;
double robot_global_y = 0.0;
double robot_global_heading_degrees = 0.0; // Assuming 0 degrees is along the positive X-axis

// Keep track of the sensor values *before* the last pose update
double last_cumulative_distance = 0.0;
double last_cumulative_angle = 0.0;

// Calibration for the wheels
const int left_Wheel_Speed = 100; // Renamed for clarity
const int right_Wheel_Speed = 100; // Renamed for clarity
const int square_Width = 310; // mm

const int bump_reverse = 150; // mm (Increased standard reverse)
const int bump_dodge = 250; // mm (Standard dodge distance)

// Calibration for the turns
const double angle_calibration = 0.9 ; // Adjust as needed
const double drive_calibration = 0.95;
volatile bool robot_stuck = false;
volatile bool bump_stuck = false;
const double turn_speed = 0.3;

void initialize_pose(oi_t *sensor_data) {
    oi_update(sensor_data); // Get initial readings
    last_cumulative_distance = sensor_data->distance;
    last_cumulative_angle = sensor_data->angle;
    robot_global_x = 0.0;
    robot_global_y = 0.0;
    robot_global_heading_degrees = 0.0;
    print_robot_pose(); // Print initial pose
}

void update_robot_pose(double distance_increment_mm, double angle_increment_degrees) {

    // Use the heading *before* the turn to calculate XY displacement
    double current_heading_rad = robot_global_heading_degrees * M_PI / 180.0;

    // Update global position
    robot_global_x += distance_increment_mm * cos(current_heading_rad);
    robot_global_y += distance_increment_mm * sin(current_heading_rad);

    // Update global heading
    robot_global_heading_degrees += angle_increment_degrees;

    // Normalize heading to be within [0, 360) degrees
    while (robot_global_heading_degrees >= 360.0) {
        robot_global_heading_degrees -= 360.0;
    }
    while (robot_global_heading_degrees < 0.0) {
        robot_global_heading_degrees += 360.0;
    }
    print_robot_pose();
}

void print_robot_pose() {
    char print_buf[100];
    sprintf(print_buf, "POSE %f %f %f\n", robot_global_x, robot_global_y, robot_global_heading_degrees);
    uart_sendStr(print_buf);
    uart_sendStr("MOVE\n");
}

void turn_right(oi_t *sensor_data, double degrees) {
        oi_update(sensor_data); // Update sensor data before starting
        degrees = degrees*angle_calibration;
        double sum=0.0;
        double target_angle = sensor_data->angle - degrees;
        oi_setWheels(-right_Wheel_Speed*turn_speed, left_Wheel_Speed*turn_speed);

        while (sum > target_angle) {
                oi_update(sensor_data);
                sum+=sensor_data -> angle;
        }
        oi_setWheels(0, 0); // Stop wheels

        oi_update(sensor_data); // Get final sensor state
        // Update Pose immediately after the turn
        update_robot_pose(0.0, degrees/angle_calibration);
}

void turn_left(oi_t *sensor_data, double degrees) {
    oi_update(sensor_data); // Update sensor data before starting
        degrees = degrees*angle_calibration;
            double target_angle = sensor_data->angle + degrees;
            double sum=0.0;
            oi_setWheels(right_Wheel_Speed*turn_speed, -left_Wheel_Speed*turn_speed);
            while (sum < target_angle) {
                oi_update(sensor_data);
                sum+=sensor_data -> angle;
            }
        oi_setWheels(0, 0);
        oi_update(sensor_data); // Get final sensor state

        // Update Pose immediately after the turn
        update_robot_pose(0.0, -degrees/angle_calibration);
}

void move_forward(oi_t *sensor_data, double distance_mm) {

    if (distance_mm <= 0) return; // Don't move if distance is zero or negative

        oi_update(sensor_data); // Update sensor data before starting
        double target_distance = sensor_data->distance + (distance_mm*drive_calibration);

        oi_setWheels(right_Wheel_Speed, left_Wheel_Speed);

        double sum=0;
        double upper = 2750;
        double lower = 1000;
        while (sum < target_distance) {
							if (robot_stuck) {
							uart_sendStr("INFO: Robot halted by obstacle. Please move backward first.\n");
							return; 
						}
                    oi_update(sensor_data);
                    sum+=sensor_data -> distance;

                    if (sensor_data->cliffLeftSignal < lower){
                                //move_backward(sensor_data,50);
                                oi_setWheels(0,0);
                                send_HoleMSG();
								robot_stuck = true;
                                continue;
                            }

                           if (sensor_data->cliffFrontLeftSignal > upper){
                                move_backward(sensor_data,50);
                               oi_setWheels(0,0);
                                uart_sendStr("BOUND\n");
								robot_stuck = true;  
                                continue;
                            }

                             if (sensor_data->cliffFrontLeftSignal < lower)
                            {
                                move_backward(sensor_data, 50);
                               oi_setWheels(0, 0);
                                  send_HoleMSG();
								robot_stuck = true;  
                                continue;
                            }

                             if (sensor_data->cliffFrontRightSignal > upper)
                            {
                                move_backward(sensor_data, 50);
                               oi_setWheels(0, 0);
                                uart_sendStr("BOUND\n");
								robot_stuck = true;   
                                continue;
                            }

                            if (sensor_data->cliffFrontRightSignal < lower)
                            {
                                move_backward(sensor_data, 50);
                               oi_setWheels(0, 0);
                                  send_HoleMSG();
								robot_stuck = true;  
                                continue;
                            }

                            if (sensor_data->cliffRightSignal < lower)
                            {
                               // move_backward(sensor_data, 50);
                                oi_setWheels(0, 0);
                                  send_HoleMSG();
								robot_stuck = true;  
                                continue;
                            }
                }
        oi_setWheels(0, 0); // Stop wheels
        oi_update(sensor_data); // Get final sensor state

        update_robot_pose(distance_mm, 0.0);

}
void send_HoleMSG(){
	if(!robot_stuck){
		uart_sendStr("HOLE\n");
	}
	else{
		uart_sendStr("INFO: Robot halted by obstacle. Please move backward first.\n");
	}

}

void move_backward(oi_t *sensor_data, double distance_mm) {
    if (distance_mm <= 0) return; // Don't move if distance is zero or negative

        oi_update(sensor_data); // Update sensor data before starting
        double start_distance = sensor_data->distance;
        double target_distance = sensor_data->distance - distance_mm;
        double sum=0;

        oi_setWheels(-right_Wheel_Speed, -left_Wheel_Speed);
        while (sum> target_distance) {
            oi_update(sensor_data);
            sum+=sensor_data->distance ;
        }
        oi_setWheels(0, 0);
        oi_update(sensor_data); // Get final sensor state
        update_robot_pose(-distance_mm, 0.0);
		robot_stuck = false;
		bump_stuck = false;
}

void bump_forward(oi_t *sensor_data, double distance_mm) {

    oi_update(sensor_data); // Update sensor data before starting
    double target_distance = sensor_data->distance + (distance_mm*drive_calibration);
    double sum = 0;
    
    while (sum < target_distance) {

        oi_setWheels(right_Wheel_Speed, left_Wheel_Speed);
        oi_update(sensor_data);
        sum+=sensor_data -> distance;
		// if ((sensor_data->bumpLeft || sensor_data->bumpRight) & target_distance > 150)
        if ((sensor_data->bumpLeft || sensor_data->bumpRight)) {
            oi_setWheels(0, 0);
            handle_collision(sensor_data);
            sum = target_distance;
        }

        lcd_printf("%f", sum);
    }
    oi_setWheels(0, 0);
    oi_update(sensor_data); // Get final sensor state

    // Update Pose immediately after the move
    //double final_distance_moved = sensor_data->distance - start_distance;
    update_robot_pose(distance_mm, 0.0);
}

//This function takes the servo angle, and a ping reading,
//and uses trigonometry to calculate the angle for the turn centered on the middle of the bot,
//instead of from the servo head.
//Returns the correct distance to drive based on the trig.
void send_BumpMSG(){
	if(!bump_stuck){
		uart_sendStr("BUMP\n");
	}
	else{
		uart_sendStr("INFO: We Hit an OBJECT. PLEASE BACKUP\n");
	}
	
	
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
        //turn_left(sensor_data, 90);
       // move_forward(sensor_data, bump_dodge);
        //turn_right(sensor_data, 90);
		send_BumpMSG();
		bump_stuck= true;
		
    } if (leftbump == 1) {
        //lcd_printf("left was bumped!");
        //turn_right(sensor_data, 90);
        //move_forward(sensor_data, bump_dodge);
       // turn_left(sensor_data, 90);
		send_BumpMSG();
		bump_stuck= true;
    } if (rightbump == 1 && leftbump == 1) {
        //lcd_printf("Both were bumped!");
        //turn_left(sensor_data, 90);
        //move_forward(sensor_data, bump_dodge);
        //turn_right(sensor_data, 90);
		send_BumpMSG();
		bump_stuck= true;
    } else{
        //lcd_printf("Nothing was bumped!");
    }
    rightbump = 0;
    leftbump = 0;
}








