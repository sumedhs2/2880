#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <inc/tm4c123gh6pm.h>
#include "Timer.h"
#include "open_interface.h"
#include "movement.h"
#include "uart-interrupt.h"


void main(){
    timer_init();
        lcd_init();
        oi_t *sensor_data = oi_alloc();
        oi_init(sensor_data);
        uart_interrupt_init();

        while(1){
            char buffer[100];
            sprintf(buffer,"%.3f,%.3f,%.3f", 5.00,45.00,5.00);
            uart_sendStr(buffer);
        }
}
