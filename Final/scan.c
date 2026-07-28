/**
 * Scan macros for Cybot
 * Designed for CPRE 2880 Final Project
 * @Author Blane_F
 */

#include "ping.h"
#include "ADC.h"
#include <inc/tm4c123gh6pm.h>
#include "Timer.h"
#include "lcd.h"
#include "uart-interrupt.h"
#include "servo.h"
#include <stdio.h>
#include <math.h>
#include "open_interface.h"
#include "movement.h"

int removeIntByIndex(int arr[], int size, int indexToRemove);
int removeFloatByIndex(float arr[], int size, int indexToRemove);
int removeDoubleByIndex(double arr[], int size, int indexToRemove);
int find_largest_opening_angle(int num_objects, int start_scan_angle, int end_scan_angle);
void putty_output(int num_objects);

const int Ping_Count = 3;
const int IR_Count = 5;
const int Scan_Width = 1;

const int calibrate_sample = 10;
const int calibrate_offset = 200;
const int calibrate_zones = 5;

const double minimum_Width = 2.5;

const double GOAL_POST_WIDTH_MM = 50.0;
const double GOAL_SEPARATION_MM = 400.0;
const double SEPARATION_TOLERANCE_MM = 75.0;
const double MAX_GOAL_DISTANCE_MM = 2000.0;
const double MIN_GOAL_DISTANCE_MM = 0.0;
const double ANGLE_TOLERANCE_DEG = 2.0;
const double GOAL_PASS_THROUGH_MM = 200.0;


const double EXPLORE_DISTANCE_MM = 600.0; // How far to move forward when exploring (60cm)
const double EXPLORE_TURN_INCREMENT_DEG = 90.0;

// --- Define Exploration Parameters ---
const double MIN_EXPLORE_MOVE_MM = 150.0;
const double MAX_EXPLORE_MOVE_MM = 800.0;
const double ROBOT_SAFETY_BUFFER_MM = 350.0; // Robot length/radius + buffer
const int SCAN_START_ANGLE = 0;
const int SCAN_END_ANGLE = 180;
const int PING_SAMPLE_COUNT = 3;

const double SENSOR_FORWARD_OFFSET_MM = 155.0;

double calibrator;

double ir_array[180];

//This stores the "middle" of objects detected by scan
//It shouldn't have to be this large
int object_angle_array[180];
int object_start_array[180];
int object_end_array[180];

//This stores the distance of objects from the ping sensor
float object_distance_array[180];

//This stores the width of objects
double object_width_array[180];

void scan_init(void){
	ADC_init();
    ping_init();
    servo_init();

}

void set_calibrator(double new_calibrator){
	calibrator = new_calibrator;
}

//Loads IR_Array with values from IR sensor
void IR_scan(int start_angle, int end_angle){

	memset(ir_array, 0, sizeof(ir_array));

	for(start_angle; start_angle <= end_angle; start_angle += Scan_Width){
		ir_array[start_angle] = ir_Avg(start_angle, IR_Count);

		char print[100];
		sprintf(print, "IR: %.2f V Angle: %d \r\n", ir_array[start_angle], start_angle);
		//uart_sendStr(print);//Send to PuTTy
		//uart_sendStr("\r\n");//Send to PuTTy
		//lcd_printf(print);//Send to LCD


		//timer_waitMillis(20);
	}


}

//Loads the ir_spike_array with the angle corresponding to the center of spikes
int angle_calc(int start_angle, int end_angle, int average_width){
	memset(object_angle_array, -1, sizeof(ir_array));
	int index = 0;
	int object_start = -1;
	int object_end = -1;
	double target_angle = 0;
	
	for(;start_angle <= end_angle; start_angle += Scan_Width){

		if(ir_array[start_angle] > calibrator && ir_array[start_angle+1] > calibrator){
            //uart_sendStr("IR Greater \r\n");
            if (object_start == -1){
            	object_start = start_angle;
            	object_start_array[index] = object_start;
            } 
            object_end = start_angle;          //keep updating end angle to the current angle
        	object_end_array[index] = object_end;
        }

        //No object present
        else {
            if (object_start != -1) {
                target_angle = (object_start + object_end)/2; //point to the center of the object
                object_angle_array[index] = target_angle;
                index++;
                }
                //start looking for next edge
                object_start = -1;
            }
	}
	return index;
}

void distance_scan(int num_objects) {
    memset(object_distance_array, -1, sizeof(object_distance_array));
    int i = 0;
    for (i = 0; i < num_objects; i++) {
        if (object_angle_array[i] == -1) {
            object_distance_array[i] = -1.0;
            continue; // Skip if somehow marked invalid
        }

        int high_ping_streak = 0; // Counter for consecutive pings > 90 for this object
        float current_distance = -1.0; // To store the result of the ping
        char print[100];
        while (high_ping_streak < 5) {
            current_distance = ping_Avg(object_angle_array[i], Ping_Count);
            if (current_distance > 90.0) {
                high_ping_streak++; // Increment streak count
                if (high_ping_streak >= 2) {
                    // Reached 5 consecutive high pings
                    object_distance_array[i] = -1.0; // Set distance to zero
                    sprintf(print, "Obj %d (Angle %d): Set to 0.0 after 3 pings > 90.\r\n", i, object_angle_array[i]);
                    //uart_sendStr(print);
                    break; // Exit the inner while loop, move to the next object
                }
                else {
                    timer_waitMillis(100); // Wait before the next ping for this object
                }
            }
            else {
                object_distance_array[i] = current_distance; // Store the valid distance
                sprintf(print, "Obj %d (Angle %d): Valid distance %.2f recorded.\r\n", i, object_angle_array[i], current_distance);
                //uart_sendStr(print);
                break; // Exit the inner while loop, move to the next object
            }
        }

    timer_waitMillis(100);
    }
}

void width_calc(int num_objects){
	int i;
	memset(object_width_array, -1, sizeof(object_width_array)); // Keep memset as is
	for (i = 0; i < num_objects; i++) { // Loop up to num_objects
	    if (object_angle_array[i] == -1) { // Check consistency
	        continue;
	    }
	    // Use 'i' instead of 'index'
	    double object_radial = object_end_array[i] - object_start_array[i]; // Corrected subtraction
	    double theta = object_radial * M_PI / 180.0;
	    // Check for valid distance before using it
	    if (object_distance_array[i] <= 0) { // Distance must be positive
	        object_width_array[i] = 0.0; // Or some other indicator of invalid width
	    } else {
	         object_width_array[i] = 2.0 * object_distance_array[i] * tan(theta / 2.0); // Use 2.0
	    }

		char print[100];
		sprintf(print, "Width: %.2f V Angle: %d \r\n", object_width_array[i], object_angle_array[i]);
		//uart_sendStr(print);
	}
}

int data_clean(int num_objects){
    int i;
    for (i = num_objects - 1; i >= 0; i--) {
        if (object_width_array[i] < minimum_Width || object_width_array[i] == -1.0 || object_distance_array[i] <= 0 || object_width_array[i] > 30) {

        // Pass the *current* number of elements (num_objects) to remove funcs
        // Note: These remove functions just shift, they don't resize.
        removeDoubleByIndex(object_width_array, num_objects, i);
        removeIntByIndex(object_start_array, num_objects, i);
        removeIntByIndex(object_end_array, num_objects, i);
        removeIntByIndex(object_angle_array, num_objects, i);
        removeFloatByIndex(object_distance_array, num_objects, i);

        //Decrement the count of valid objects
        num_objects-=1;
        }
        if (object_width_array[i] >= minimum_Width && object_width_array[i] < 12){
            object_width_array[i] = 5;
        }
        else if (object_width_array[i] >= 12 && object_width_array[i] < 25){
            object_width_array[i] = 10;
        }
        else{
            object_width_array[i] = -1;
        }
    }
    return num_objects; // Return the updated count
}

int cy_scan(int start_angle, int end_angle, int average_width){
    calibrator = ir_Calibrator(calibrate_zones, calibrate_offset, calibrate_sample);

	IR_scan(start_angle, end_angle);
	int num_objects = angle_calc(start_angle, end_angle, average_width);
	distance_scan(num_objects);
	width_calc(num_objects);
	num_objects = data_clean(num_objects);
	putty_output(num_objects);
	return num_objects;
}

void putty_output(int num_objects){
	int i = 0;
	char print[100];

	sprintf(print, "Calibrated to: %.2f \r\n", calibrator);
	//uart_sendStr(print);
	for(i = 0; i < num_objects; i++){
		if(object_width_array[i] == -1 || object_distance_array[i] == -1){
			return;
		}
		/*
		uart_sendStr("\n");
        uart_sendStr("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\r\n");

        sprintf(print, "Object: %d\r\n", i);
        uart_sendStr(print);//Send to PuTTy

		sprintf(print, "Target Angle: %d Degrees \r\n", object_angle_array[i]);
        uart_sendStr(print);//Send to PuTTy

        sprintf(print, "Target Distance: %.2f Cm \r\n", object_distance_array[i]);
        uart_sendStr(print);//Send to PuTTy

        sprintf(print, "Width: %.2f cm \r\n", object_width_array[i]);
        uart_sendStr(print);//Send to PuTTy

        sprintf(print, "Start Angle: %d degrees \r\n", object_start_array[i]);
        uart_sendStr(print);//Send to PuTTy

        sprintf(print, "Middle Angle: %d degrees \r\n", object_angle_array[i]);
        uart_sendStr(print);//Send to PuTTy

        sprintf(print, "End Angle: %d degrees \r\n", object_end_array[i]);
        uart_sendStr(print);//Send to PuTTy

        uart_sendStr("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX\r\n");
        uart_sendStr("\n");
        */
		sprintf(print, "ANGLE %d DIST %.2f WIDTH %.2f\n", object_angle_array[i], object_distance_array[i]/10.0, object_width_array[i]);
		uart_sendStr(print);//Send to PuTTy



	}
	int k;
	for(k = 0; k <=180; k++){
	    sprintf(print, "IR_RAW %d %f\n", k, ir_array[k]);
	    uart_sendStr(print);
	}
	uart_sendStr("END\n");
}

int removeIntByIndex(int arr[], int size, int indexToRemove) {
    
    //Validate index
    if (indexToRemove < 0 || indexToRemove >= size) {
        //fprintf(stderr, "Error: Index %d is out of bounds for array size %d.\n", indexToRemove, *size);
        return 0; // Indicate failure: Invalid index
    }

    int i = 0;
    for (i = indexToRemove; i < size - 1; i++) {
        arr[i] = arr[i + 1];
    }

    return 1;
}

int removeFloatByIndex(float arr[], int size, int indexToRemove) {
    
    //Validate index
    if (indexToRemove < 0 || indexToRemove >= size) {
        //fprintf(stderr, "Error: Index %d is out of bounds for array size %d.\n", indexToRemove, *size);
        return 0; // Indicate failure: Invalid index
    }
    int i = 0;
    //Shift
    for (i = indexToRemove; i < size - 1; i++) {
        arr[i] = arr[i + 1];
    }

    return 1;
}

int removeDoubleByIndex(double arr[], int size, int indexToRemove) {
    
    //Validate index
    if (indexToRemove < 0 || indexToRemove >= size) {
        //fprintf(stderr, "Error: Index %d is out of bounds for array size %d.\n", indexToRemove, *size);
        return 0; // Indicate failure: Invalid index
    }
    int i = 0;
    //Shift
    for (i = indexToRemove; i < size - 1; i++) {
        arr[i] = arr[i + 1];
    }

    return 1;
}
