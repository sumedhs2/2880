/*
 * movement.h
 *
 *  Created on: Feb 7, 2025
 *      Author: blanef
 */

#ifndef MOVEMENT_H_
#define MOVEMENT_H_

void turn_right(oi_t *sensor_data, double degrees);

void turn_left(oi_t *sensor_data, double degrees);

void move_forward(oi_t *sensor_data, double distance_mm);

void move_backward(oi_t *sensor_data, double distance_mm);
void bump_forward(oi_t *sensor_data, double distance_mm, int angle);

double turn_To_Object(oi_t *sensor_data, double angle_one, double hypo);

//void handle_collision(oi_t *sensor_data, int angle);

#endif /* MOVEMENT_H_ */
