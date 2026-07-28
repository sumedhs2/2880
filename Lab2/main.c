/// Simple 'Hello, world' program
/**
 * This program prints "Hello, world" to the LCD screen
 * @author Chad Nelson
 * @date 06/26/2012
 *
 * updated: phjones 9/3/2019
 * Description: Added timer_init call, and including Timer.h
 */

#include "Timer.h"
#include "lcd.h"
#include "open_interface.h"
#include "movement.h"

int main (void) {

    timer_init();
    lcd_init();
    oi_t *sensor_data = oi_alloc();
    oi_init(sensor_data);

    double target_distance = 2000;
      double total_distance = 0;

      while (total_distance < target_distance) {
          oi_setWheels(100, 100);
          oi_update(sensor_data);

          if (sensor_data->bumpLeft || sensor_data->bumpRight) {
              oi_setWheels(0, 0);
              handle_collision(sensor_data);
             total_distance-=150;
          }

          total_distance += sensor_data->distance;
         lcd_printf("%f", total_distance);
      }


      oi_setWheels(0, 0);
      oi_free(sensor_data);
      return 0;
}
