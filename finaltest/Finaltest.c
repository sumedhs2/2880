/*
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <inc/tm4c123gh6pm.h>
#include "Timer.h"
#include "lcd.h"
#include "open_interface.h"
#include "movement.h"
#include "uart-interrupt.h"
#include "ADC.h"
#include "ping.h"
#include "servo.h"
#include "button.h"

// Constants
#define SAFE_DISTANCE 15.0 // Minimum safe distance from obstacles (cm)
#define SCAN_WIDTH 5       // Servo scan step size (degrees)
#define MIN_OBJECT_WIDTH 3.5 // Minimum object width to consider (cm)
#define MAX_EXPIRATION_TIME 14 // Maximum expiration time for objects (seconds)

// Predefined object widths (cm)
const double OBJECT_WIDTHS[] = {5.0, 10.0, 15.0};
const int NUM_OBJECT_WIDTHS = 3;

// Struct for detected objects
typedef struct {
    double angle;
    double distance;
    double width;
    double classificationProbability;
    uint32_t lastDetectedTime; // Timestamp of the last detection
} Object;

// Function prototypes
void calibrateSensors(double *irBaseline, double *pingBaseline);
void detectObjects(Object objects[], int *objectCount, double irBaseline, double pingBaseline);
void updateObjectList(Object objects[], int *objectCount);
double calculateClassificationProbability(double measuredWidth);
void navigateToTarget(oi_t *sensor_data, Object objects[], int *objectCount, double safeDistance);
void avoidObstacle(oi_t *sensor_data, Object *obstacle);
void moveToTarget(oi_t *sensor_data, double targetX, double targetY);

void main(void) {
    // Initialization
    timer_init();
    lcd_init();
    oi_t *sensor_data = oi_alloc();
    oi_init(sensor_data);
    ping_init();
    ADC_init();
    servo_init();
    uart_interrupt_init();

    // Calibration
    double irBaseline, pingBaseline;
    calibrateSensors(&irBaseline, &pingBaseline);

    // Object detection and navigation
    Object objects[20];
    int objectCount = 0;

    while (1) {
        detectObjects(objects, &objectCount, irBaseline, pingBaseline);
        updateObjectList(objects, &objectCount);
        navigateToTarget(sensor_data, objects, &objectCount, SAFE_DISTANCE);
    }

    oi_free(sensor_data);
}

void calibrateSensors(double *irBaseline, double *pingBaseline) {
    *irBaseline = IR_Calibrator(10, 100, 5); // 10 zones, 100 offset, 5 samples per zone

    double pingSum = 0;
    int i;
    for ( i= 0; i < 10; i++) {
        pingSum += ping_getDistance();
        timer_waitMillis(100);
    }
    *pingBaseline = pingSum / 10;

    lcd_printf("IR Baseline: %.2f\nPing Baseline: %.2f", *irBaseline, *pingBaseline);
}

void detectObjects(Object objects[], int *objectCount, double irBaseline, double pingBaseline) {
    int angle;
    uint32_t currentTime = timer_getMillis() / 1000; // Current time in seconds

    for (angle = 0; angle <= 180; angle += SCAN_WIDTH) {
        servo_move(angle);
        double irValue = ir_Avg(angle, 5);
        double pingDistance = ping_getDistance();

        if (irValue > irBaseline && pingDistance < pingBaseline) {
            double theta = SCAN_WIDTH * (M_PI / 180.0); // Convert to radians
            double width = 2 * pingDistance * tan(theta / 2);

            // Add or update object in the list
            bool updated = false;
            int i;
            for ( i = 0; i < *objectCount; i++) {
                if (fabs(objects[i].angle - angle) < SCAN_WIDTH) {
                    objects[i].distance = pingDistance;
                    objects[i].width = width;
                    objects[i].classificationProbability = calculateClassificationProbability(width);
                    objects[i].lastDetectedTime = currentTime;
                    updated = true;
                    break;
                }
            }

            if (!updated && *objectCount < 20) {
                objects[*objectCount].angle = angle;
                objects[*objectCount].distance = pingDistance;
                objects[*objectCount].width = width;
                objects[*objectCount].classificationProbability = calculateClassificationProbability(width);
                objects[*objectCount].lastDetectedTime = currentTime;
                (*objectCount)++;
            }
        }
        timer_waitMillis(50);
    }
}

void updateObjectList(Object objects[], int *objectCount) {
    uint32_t currentTime = timer_getMillis() / 1000; // Current time in seconds
    int i,j;
    for ( i = 0; i < *objectCount; i++) {
        double expirationTime = MAX_EXPIRATION_TIME * objects[i].classificationProbability;
        if ((currentTime - objects[i].lastDetectedTime) > expirationTime) {
            // Remove expired object
            for ( j = i; j < *objectCount - 1; j++) {
                objects[j] = objects[j + 1];
            }
            (*objectCount)--;
            i--; // Adjust index after removal
        }
    }
}

double calculateClassificationProbability(double measuredWidth) {
    double minDifference = fabs(measuredWidth - OBJECT_WIDTHS[0]);
    double closestWidth = OBJECT_WIDTHS[0];
    int i;
    for ( i = 1; i < NUM_OBJECT_WIDTHS; i++) {
        double difference = fabs(measuredWidth - OBJECT_WIDTHS[i]);
        if (difference < minDifference) {
            minDifference = difference;
            closestWidth = OBJECT_WIDTHS[i];
        }
    }

    // Classification probability is inversely proportional to the difference
    double classificationProbability = 1.0 - (minDifference / closestWidth);
    if (classificationProbability < 0) classificationProbability = 0;
    return classificationProbability;
}

void navigateToTarget(oi_t *sensor_data, Object objects[], int *objectCount, double safeDistance) {
    double targetX = 1000; // Example target coordinates (mm)
    double targetY = 1000;
    double currentX = 0, currentY = 0;
    double angleToTarget, distanceToTarget;

    while (1) {
        distanceToTarget = sqrt(pow(targetX - currentX, 2) + pow(targetY - currentY, 2));
        angleToTarget = atan2(targetY - currentY, targetX - currentX) * (180.0 / M_PI);

        if (distanceToTarget < safeDistance) {
            oi_setWheels(0, 0);
            lcd_printf("Reached Target!");
            break;
        }
        int i;
        for ( i = 0; i < *objectCount; i++) {
            if (objects[i].distance < safeDistance) {
                avoidObstacle(sensor_data, &objects[i]);
                break;
            }
        }

        turn_To_Object(sensor_data, angleToTarget, distanceToTarget);
        move_forward(sensor_data, distanceToTarget / 2);

        currentX += distanceToTarget * cos(angleToTarget * (M_PI / 180.0));
        currentY += distanceToTarget * sin(angleToTarget * (M_PI / 180.0));
    }
}

void avoidObstacle(oi_t *sensor_data, Object *obstacle) {
    if (obstacle->angle < 90) {
        turn_left(sensor_data, 45);
    } else {
        turn_right(sensor_data, 45);
    }
    move_forward(sensor_data, 200);
}

void moveToTarget(oi_t *sensor_data, double targetX, double targetY) {
    double angleToTarget = atan2(targetY, targetX) * (180.0 / M_PI);
    double distanceToTarget = sqrt(targetX * targetX + targetY * targetY);

    turn_To_Object(sensor_data, angleToTarget, distanceToTarget);
    move_forward(sensor_data, distanceToTarget);
}
*/
