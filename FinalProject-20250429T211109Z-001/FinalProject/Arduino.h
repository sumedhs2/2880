#ifndef Arduino_h
#define Arduino_h

#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <inc/hw_memmap.h>
#include <inc/hw_types.h>
#include <inc/hw_gpio.h>
#include <driverlib/sysctl.h>
#include <driverlib/gpio.h>
#include <driverlib/pin_map.h>
#include <driverlib/timer.h>
#include <driverlib/interrupt.h>
#include <driverlib/cpu.h>
#include <inc/tm4c123gh6pm.h>

#define MICROS_PER_TICK 64999UL // Number of microseconds in one timer cycle (65ms)

volatile unsigned long _timeout_ticks = 0;
unsigned char _running = 0;

void timer_init(void);
void timer_stop(void);
void timer_pause(void);
void timer_resume(void);
unsigned long timer_getMillis(void);
unsigned long timer_getMicros(void);
void timer_waitMicros(uint32_t delay_time);
void timer_waitMillis(uint32_t delay_time);

// Interrupt Service Routine (ISR) for Timer5
void timer_clockTickHandler(void);

// Pin modes
#define INPUT 0x0
#define OUTPUT 0x1
#define INPUT_PULLUP 0x2

// Digital pin states
#define HIGH 0x1
#define LOW  0x0

// Interrupt modes
#define CHANGE 1
#define FALLING 2
#define RISING 3

// Arduino functions
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t val);
int digitalRead(uint8_t pin);
void analogWrite(uint8_t pin, int val);
void delay(unsigned long ms);
void delayMicroseconds(unsigned int us);
unsigned long millis(void);
unsigned long micros(void);

#endif
