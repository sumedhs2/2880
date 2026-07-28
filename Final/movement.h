/*
 * movement.h
 *
 *  Created on: Feb 7, 2025
 *      Author: blanef
 */

#ifndef MOVEMENT_H_
#define MOVEMENT_H_
void initialize_pose(oi_t *sensor_data);
void turn_right(oi_t *sensor_data, double degrees);

void turn_left(oi_t *sensor_data, double degrees);

void move_forward(oi_t *sensor_data, double distance_mm);

void move_backward(oi_t *sensor_data, double distance_mm);
void bump_forward(oi_t *sensor_data, double distance_mm, oi_t *self);

double turn_To_Object(oi_t *sensor_data, double angle_one, double hypo);

void update_robot_pose(double distance_increment_mm, double angle_increment_degrees);
void cliff(oi_t *sensor_data);
void print_robot_pose();
void drive_rhombus(oi_t *sensor_data);

void handle_collision(oi_t *sensor_data);

#endif /* MOVEMENT_H_ */
