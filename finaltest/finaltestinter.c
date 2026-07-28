/*#include <stdint.h>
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
#include "cyBot_Scan.h"
// Constants
#define SAFE_DISTANCE 15.0 // Minimum safe distance from obstacles (cm)
#define ROOMBA_DIAMETER 34.0 // Diameter of Roomba 600 series (cm)
#define SAFETY_MARGIN 1.15   // 15% safety margin
#define BUOY_SIGNAL_LEFT 164 // Example signal code for the left buoy
#define BUOY_SIGNAL_RIGHT 168 // Example signal code for the right buoy
#define FORCE_FIELD_SIGNAL 161 // Example signal code for the force field
#define MAX_HEADING_CHANGE 90 // Maximum heading change when avoiding obstacles (degrees)

// Function prototypes
void sendObjectData(double x, double y, double z);
void navigateToDock(oi_t *sensor_data);
void avoidObstacle(oi_t *sensor_data, double obstacleDistance, double obstacleAngle);
bool canNavigateAround(double obstacleDistance, double obstacleWidth);
void adjustHeading(oi_t *sensor_data, double newHeading);
bool checkBuoySignal(oi_t *sensor_data);
bool checkForceFieldSignal(oi_t *sensor_data);
bool checkCliffSensors(oi_t *sensor_data);
bool checkBumpSensors(oi_t *sensor_data);
double calculateDeviance(double currentHeading, double desiredHeading);
double calculateError(double currentX, double currentY, double targetX, double targetY);
double calculateVariance(double sensorReading, double baseline);
unsigned int start_time = 0;
void main(void) {
    // Initialization
    timer_init();
    lcd_init();
    ping_init();
    oi_t *sensor_data = oi_alloc();
    oi_init(sensor_data);
    uart_interrupt_init();
    ADC_init();
    servo_init();




    // Navigate to the dock
    navigateToDock(sensor_data);

    oi_free(sensor_data);
}

void sendObjectData(double x, double y, double z) {
    char buffer[128];
    sprintf(buffer, "%.2f,%.2f,%.2f\n", x, y, z); // Format: "x,y,z"
    uart_sendStr(buffer); // Send the formatted string via UART
    lcd_printf("Sent: %s", buffer); // Debugging output on LCD

}
void Control_Schedule(oi_t *sensor_data){
    while(!dock_signal()){
        Guidance(oi_t *sensor_data);
    }
}
void Guiadance(oi_t *sensor_data){
    int scanexp=timer_getMillis()+4000;
    while(timer_getMillis()<scanexp){
      if(timer_interruptcliff_guidance<=3){
          oi_setWheels(170,120);
      }
      else{
          oi_setWheels(120,170);
      }

    }

}
void navigateToDock(oi_t *sensor_data) {


  /*  double currentHeading = 0;
    double targetX = 0, targetY = 0; // Dock coordinates (assumed to be at origin)
    cyBOT_Scan_t scan_data;
    oi_update(sensor_data);
         int irleft;
         int irright;
         int omni;
         irleft = sensor_data->lightBumpCenterLeftSignal;
         irright = sensor_data->virtualWall;
         omni= sensor_data->infraredCharOmni;
    while (omni!=161) {
        // Check for cliff sensors
        if (checkCliffSensors(sensor_data)) {
            lcd_printf("Cliff detected!\nReversing...");
            move_backward(sensor_data, 100);
            turn_left(sensor_data, 45);
            continue;
        }

        // Check for bump sensors
        if (checkBumpSensors(sensor_data)) {
            lcd_printf("Bump detected!\nAvoiding...");
            move_backward(sensor_data, 100);
            turn_left(sensor_data, 45);
            continue;
        }

        // Check for buoy signals
        if (checkBuoySignal(sensor_data)) {
            lcd_printf("Buoy signal detected!\nAligning...");
            double leftSignal = sensor_data->infraredCharLeft;
            double rightSignal = sensor_data->infraredCharRight;

            // Adjust heading based on buoy signals
            if (leftSignal > rightSignal) {
                turn_left(sensor_data, 15);
            } else if (rightSignal > leftSignal) {
                turn_right(sensor_data, 15);
            }
            continue;
        }


        // Check for obstacles directly in front
        double obstacleDistance = scan_data.sound_dist;
        if (obstacleDistance < (ROOMBA_DIAMETER * SAFETY_MARGIN)) {
            double obstacleWidth = 2 * obstacleDistance * tan((ROOMBA_DIAMETER / 2.0) * (M_PI / 180.0));
            if (!canNavigateAround(obstacleDistance, obstacleWidth)) {
                // Obstacle detected and cannot navigate around it
                avoidObstacle(sensor_data, obstacleDistance, currentHeading);
                continue;
            }
        }

        // Calculate error and deviance
        double error = calculateError(0, 0, targetX, targetY); // Assuming dock is at origin
        double deviance = calculateDeviance(currentHeading, 0); // Assuming desired heading is 0

        lcd_printf("Error: %.2f\nDeviance: %.2f", error, deviance);

        // Send object data to the GUI
        sendObjectData(targetX, targetY, 0); // Replace with actual object coordinates

        // Drive forward
        move_forward(sensor_data, 100);


    // Lock onto the dock and park
    while (!checkForceFieldSignal(sensor_data)) {
        move_forward(sensor_data, 50);
        oi_update(sensor_data);
    }
        //iroi(sensor_data);
    }
    lcd_printf("Docked successfully!");
    oi_setWheels(0, 0);
}
bool dock_signal(oi_t *sensor_data){
      oi_update(sensor_data);
      int irleft;
      int irright;
      int omni;
      irleft = sensor_data->infraredCharLeft;
      irright = sensor_data->infraredCharRight;
      omni= sensor_data->infraredCharOmni;
      while(irleft!=0||irright!=0||omni!=0){
          if (start_time == 0) {
                      // Start the timer if it's the first time the variables are non-zero
                      start_time = timer_getMillis();
                  } else if (timer_getMillis() - start_time >= 3000) {
                      // If more than 3000 milliseconds (3 seconds) have passed
                      return 1; // Return true (1)
                  }
               else {
                  // If variables are back to zero, reset the start time
                  start_time = 0;
              }
      return 0;
      }

}

void avoidObstacle(oi_t *sensor_data, double obstacleDistance, double obstacleAngle) {
    // Change heading to avoid the obstacle
    double newHeading = obstacleAngle + MAX_HEADING_CHANGE;
    if (newHeading > 180) {
        newHeading -= 360; // Wrap around if heading exceeds 180 degrees
    }

    lcd_printf("Obstacle detected!\nChanging heading to %.2f", newHeading);
    adjustHeading(sensor_data, newHeading);
}

bool canNavigateAround(double obstacleDistance, double obstacleWidth) {
    // Check if the robot can fit through the gap
    double adjustedDiameter = ROOMBA_DIAMETER * SAFETY_MARGIN;
    return obstacleWidth > adjustedDiameter;
}

void adjustHeading(oi_t *sensor_data, double newHeading) {
    // Adjust the robot's heading to the new direction
    turn_To_Object(sensor_data, newHeading, 0);
    lcd_printf("Heading adjusted to %.2f degrees", newHeading);
}

bool checkBuoySignal(oi_t *sensor_data) {
    oi_update(sensor_data);

    int irleft;
            int irright;
            int omni;
            irleft = sensor_data->lightBumpCenterLeftSignal;
            irright = sensor_data->virtualWall;
            omni= sensor_data->infraredCharOmni;
            lcd_printf("ir val:%d , %d, %d ", irleft, irright, omni );
    return (sensor_data->infraredCharLeft == BUOY_SIGNAL_LEFT ||
            sensor_data->infraredCharRight == BUOY_SIGNAL_RIGHT);
}

bool checkForceFieldSignal(oi_t *sensor_data) {
    oi_update(sensor_data);

    // Check if all sensors detect the force field signal
    return (sensor_data->infraredCharOmni == FORCE_FIELD_SIGNAL &&
            sensor_data->infraredCharLeft == FORCE_FIELD_SIGNAL &&
            sensor_data->infraredCharRight == FORCE_FIELD_SIGNAL);
}

bool checkCliffSensors(oi_t *sensor_data) {
    oi_update(sensor_data);

    // Check for any active cliff sensors
    return (sensor_data->cliffLeft || sensor_data->cliffFrontLeft ||
            sensor_data->cliffFrontRight || sensor_data->cliffRight);
}

bool checkBumpSensors(oi_t *sensor_data) {
    oi_update(sensor_data);

    // Check for any active bump sensors
    return (sensor_data->bumpLeft || sensor_data->bumpRight);
}

double calculateDeviance(double currentHeading, double desiredHeading) {
    return fabs(currentHeading - desiredHeading);
}

double calculateError(double currentX, double currentY, double targetX, double targetY) {
    return sqrt(pow(targetX - currentX, 2) + pow(targetY - currentY, 2));
}

double calculateVariance(double sensorReading, double baseline) {
    return fabs(sensorReading - baseline);
}
*/
