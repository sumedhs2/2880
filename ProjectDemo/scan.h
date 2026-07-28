#ifndef SCAN_H_
#define SCAN_H_

#include <stdint.h>
#include <stdbool.h>
#include <inc/tm4c123gh6pm.h>
#include "driverlib/interrupt.h"

void scan_init (void);

void set_calibrator(double new_calibrator);

void IR_scan(int start_angle, int end_angle);

int angle_calc(int start_angle, int end_angle, int average_width);

void distance_scan(int num_objects);

void width_calc(int num_objects);

int data_clean(int num_objects);

void putty_output(int num_objects);

int cy_scan(int start_angle, int end_angle, int average_width);

int find_explore_drive_goal(oi_t *sensor_data, int max_exploration_moves);

int find_largest_opening_angle(int num_objects, int start_scan_angle, int end_scan_angle);

int removeIntByIndex(int arr[], int size, int indexToRemove);

int removeFloatByIndex(float arr[], int size, int indexToRemove);

int removeDoubleByIndex(double arr[], int size, int indexToRemove);

#endif /* SCAN_H_ */
