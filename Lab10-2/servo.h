/*
 * servo.h
 *
 *  Created on: Apr 9, 2025
 *      Author: kkanders
 */

#ifndef SERVO_H_
#define SERVO_H_
#include <stdint.h>
#include <stdbool.h>

void servo_init(void);

void servo_move(double degrees);

void button_move(void);

void servo_LR(int degrees, int millis);

void servo_cal_move(void);

#endif /* SERVO_H_ */
