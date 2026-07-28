/*
 * guimsghandler.c
 *
 *  Created on: May 8, 2025
 *      Author: sumedhs
 */
#include <stdio.h>
#include "open_interface.h"
#include "Timer.h"
#include "lcd.h"
#include <math.h>
#include <string.h>
#include "movement.h"
#include "uart-interrupt.h"
#include <stdbool.h>
#include "guimsghandler.h"

void IRDockSignal(oi_t *sensor_data){
    oi_update(sensor_data);
    char irbuff[100];
    int irleft;
    int irright;
    int iromni;
    irleft = sensor_data->infraredCharLeft;
    iromni = sensor_data->infraredCharOmni;
    irright = sensor_data->infraredCharRight;
    sprintf(irbuff,"IRDOCK %d %d %d\n", irleft, iromni, irright);
    uart_sendStr(irbuff);

}

