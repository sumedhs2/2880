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

void move_forward(oi_t *sensor_data, double distance_cm);

void move_backward(oi_t *sensor_data, double distance_cm);

void handle_collision(oi_t *sensor_data);

#endif /* MOVEMENT_H_ */
