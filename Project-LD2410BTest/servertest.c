/*#include "Timer.h"
#include "lcd.h"
#include "open_interface.h"
#include "movement.h"
#include <stdio.h>
#include "movement.h"
#include "uart-interrupt.h"
#include <math.h>
#include "ADC.h"
#include "ping.h"
#include "servo.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// Include for Wi-Fi (or TCP) connection setup, e.g., using an Ethernet or Wi-Fi module in your microcontroller

const int Ping_Count = 3;
const int IR_Count = 1;
const int Scan_Width = 1;
const double safe_dist=15;

const int calibrate_sample = 2;
const int calibrate_offset = 100;
const int calibrate_zones = 10;

const int minimum_Width = 3.5;

const int avoidance_Offset = 100;
const double bump_forward_offset = 50;

void uart_sendStrData(char *data);  // Function to send strings over UART (Wi-Fi in this case)

void main (void) {
    // Initialization
    timer_init();
    lcd_init();
    oi_t *sensor_data = oi_alloc();
    oi_init(sensor_data);
    ping_init();
    ADC_init();
    servo_init();
    uart_interrupt_init();

    // Servo Calibration
    // Servo initialization or calibration code here...

    // Buffer for storing formatted data
    char buffer[100];
    uart_sendStrData("READY\n");
    // Main loop
    int i=0;
    while (i<30) {
        // Read sensor data (example)
        int left = sensor_data->cliffLeftSignal;
        int frontLeft = sensor_data->cliffFrontLeftSignal;
        int frontRight = sensor_data->cliffRightSignal;
        int right = sensor_data->cliffRightSignal;
        int min = 1;
        int max = 100;
        double angle  = (rand() % (max - min + 1)) + min;
        // Simulated scan data (adjust as needed)
        // Example angle
        double distance = (rand() % (max - min + 1)) + min/10;  // Example distance (in cm)
        double width = (rand() % (max - min + 1)) + min/10;  // Example object width in cm

        // Create the message in the format the GUI expects
        sprintf(buffer, "ANGLE %.0f DIST %.2f WIDTH %.2f\n", angle, distance, width);

        // Send formatted string over UART (or Wi-Fi)
        uart_sendStrData(buffer);

        // Delay or other logic as needed
        timer_waitMillis(1000);  // Adjust delay as necessary
        i++;
    }
    uart_sendStrData("END\n");
    oi_free(sensor_data); // Clean up at the end
}

void uart_sendStrData(char *data) {
    // Send data via UART, which will be forwarded to Wi-Fi module
    uart_sendStr(data);
}
*/
