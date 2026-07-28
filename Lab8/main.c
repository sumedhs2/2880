#include <stdio.h>
#include "adc.h"
#include "uart.h"
#include "Timer.h"
#include "lcd.h"
#include "open_interface.h"
#include "cyBot_Scan.h"

double ir_Avg(int angle, int amount);
int main(void) {
    ADC_Init();
    timer_init();
        lcd_init();
        oi_t *sensor_data = oi_alloc();
        oi_init(sensor_data);
        cyBOT_init_Scan(0b111);
        uart_init();
    //Servo Calibration
    cyBOT_SERVO_cal();
    right_calibration_value=316750;
    left_calibration_value=1282750;

      // Get calibration parameters

/*
    int i = 0;
    double post_sum = 0;
    for (;i < 5; i++){
        post_sum += ir_Avg(90,5);
    }

    char send[100];
    sprintf(send, "Final Voltage: %.5f V\r\n", post_sum/5);
    sendString(send);
*/


    while(1){
        ir_Avg(90, 10);
    }

    return 0;
}

  double ir_Avg(int angle, int amount) {
        float m, b;
        ADC_Calibrate(&m, &b);
        double sum = 0;
        char send2[100];
        cyBOT_Scan_t scan_data;
        int i;
        for (i = 0; i < amount; i++) {
            cyBOT_Scan(angle, &scan_data);
            sum += ADC_GetDistance(m, b);
        }
        sprintf(send2, "Distance: %.5f cm\r\n", sum/amount);
        sendString(send2);
        return sum / amount;
    }


