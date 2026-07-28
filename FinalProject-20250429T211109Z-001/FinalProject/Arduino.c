#include <Arduino.h>
#include <driverlib/sysctl.h>
#include <driverlib/timer.h>
#include <driverlib/gpio.h>
#include <driverlib/interrupt.h>
#include <driverlib/pin_map.h>
#include <inc/hw_memmap.h>
#include <inc/tm4c123gh6pm.h>

/**
 * @brief Initializes and starts Timer5.
 */
void timer_init(void) {
    if (!_running) {
        // Enable the clock to Timer5
        SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER5);
        while (!SysCtlPeripheralReady(SYSCTL_PERIPH_TIMER5)) {
        }

        // Disable Timer5 during setup
        TimerDisable(TIMER5_BASE, TIMER_A);

        // Configure Timer5 for periodic mode
        TimerConfigure(TIMER5_BASE, TIMER_CFG_A_PERIODIC);

        // Set the timer's load value to create a 65ms interval
        TimerLoadSet(TIMER5_BASE, TIMER_A, MICROS_PER_TICK - 1);

        // Clear any existing timer interrupt
        TimerIntClear(TIMER5_BASE, TIMER_TIMA_TIMEOUT);

        // Enable the interrupt for the timer
        TimerIntEnable(TIMER5_BASE, TIMER_TIMA_TIMEOUT);

        // Set the interrupt priority (lowest possible priority)
        IntPrioritySet(INT_TIMER5A, 0x7F);  // Priority 7 (lowest)
        IntEnable(INT_TIMER5A);             // Enable the interrupt in the NVIC

        // Enable Timer5
        TimerEnable(TIMER5_BASE, TIMER_A);

        // Indicate that the timer is running
        _running = 1;
    }
}

/**
 * @brief Stops Timer5 and resets the tick count.
 */
void timer_stop(void) {
    // Disable Timer5
    TimerDisable(TIMER5_BASE, TIMER_A);

    // Reset the tick count
    _timeout_ticks = 0;

    // Reset Timer5
    TimerLoadSet(TIMER5_BASE, TIMER_A, MICROS_PER_TICK - 1);

    // Disable the Timer5 interrupt
    TimerIntDisable(TIMER5_BASE, TIMER_TIMA_TIMEOUT);

    // Disable the peripheral
    SysCtlPeripheralDisable(SYSCTL_PERIPH_TIMER5);

    _running = 0;
}

/**
 * @brief Pauses the clock at the current value.
 */
void timer_pause(void) {
    // Disable Timer5
    TimerDisable(TIMER5_BASE, TIMER_A);
    _running = 0;
}

/**
 * @brief Resumes Timer5 after a pause.
 */
void timer_resume(void) {
    // Enable Timer5
    TimerEnable(TIMER5_BASE, TIMER_A);
    _running = 1;
}

/**
 * @brief Returns the number of milliseconds that have passed since timer_init().
 *
 * @return The number of milliseconds passed.
 */
unsigned long timer_getMillis(void) {
    unsigned long ticks;
    unsigned long millis;

    // Disable interrupts to prevent inconsistencies
    TimerIntDisable(TIMER5_BASE, TIMER_TIMA_TIMEOUT);

    // Calculate the elapsed milliseconds
    millis = (MICROS_PER_TICK - TimerValueGet(TIMER5_BASE, TIMER_A) & 0xFFFF) / 1000;
    if (TimerIntStatus(TIMER5_BASE, false) & TIMER_TIMA_TIMEOUT) {
        // If the timer has overflowed
        ticks = (_timeout_ticks + 1);
        millis = 0;
    }
    else {
        ticks = _timeout_ticks;
    }

    // Re-enable interrupts
    TimerIntEnable(TIMER5_BASE, TIMER_TIMA_TIMEOUT);

    return ticks * (MICROS_PER_TICK / 1000) + millis;
}

/**
 * @brief Returns the number of microseconds that have passed since timer_init().
 *
 * @return The number of microseconds passed.
 */
unsigned long timer_getMicros(void) {
    unsigned long ticks;
    unsigned long micros;

    // Ensure the timer is running
    if (!_running) {
        timer_init();
    }

    // Disable interrupts to prevent inconsistencies
    TimerIntDisable(TIMER5_BASE, TIMER_TIMA_TIMEOUT);

    micros = MICROS_PER_TICK - TimerValueGet(TIMER5_BASE, TIMER_A) & 0xFFFF;

    if (TimerIntStatus(TIMER5_BASE, false) & TIMER_TIMA_TIMEOUT) {
        // If the timer has overflowed
        ticks = (_timeout_ticks + 1);
        micros = 0;
    }
    else {
        ticks = _timeout_ticks;
    }

    // Re-enable interrupts
    TimerIntEnable(TIMER5_BASE, TIMER_TIMA_TIMEOUT);

    return ticks * MICROS_PER_TICK + micros;
}

/**
 * @brief Pauses execution for the specified number of microseconds.
 *
 * @param delay_time Number of microseconds to pause.
 */
void timer_waitMicros(uint32_t delay_time) {
    if (delay_time <= 2) {
        return; // Account for function call overhead
    }
    else {
        delay_time -= 2; // Adjust for function call overhead
    }

    // Busy-wait loop to create a delay
    while (delay_time > 0) {
        delay_time--;
        asm("NOP");
        asm("NOP");
    }
}

/**
 * @brief Pauses execution for the specified number of milliseconds.
 *
 * @param delay_time Number of milliseconds to pause.
 */
void timer_waitMillis(uint32_t delay_time) {
    unsigned long start = timer_getMicros();
    unsigned long current_micros = start;

    while (delay_time > 0) {
        current_micros = timer_getMicros();
        if (current_micros - start >= 1000) {
            delay_time--;
            start += 1000;
        }
    }
}

/**
 * @brief Interrupt Service Routine (ISR) handler to increment the tick counter.
 */
void timer_clockTickHandler(void) {
    // Clear the interrupt flag
    TimerIntClear(TIMER5_BASE, TIMER_TIMA_TIMEOUT);

    // Increment the tick count
    _timeout_ticks++;
}

/**
 * @brief Sets the pin mode for digital pins.
 *
 * @param pin The pin number.
 * @param mode The mode (INPUT, OUTPUT, INPUT_PULLUP).
 */
void pinMode(uint8_t pin, uint8_t mode) {
    uint32_t port = pin / 8;
    uint32_t bit = pin % 8;

    // Enable the appropriate GPIO port
    switch (port) {
    case 0:
        SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
        while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOA)) {}
        break;
    case 1:
        SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
        while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB)) {}
        break;
    case 2:
        SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOC);
        while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOC)) {}
        break;
    case 3:
        SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOD);
        while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOD)) {}
        break;
    case 4:
        SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);
        while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOE)) {}
        break;
    case 5:
        SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);
        while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOF)) {}
        break;
    }

    // Set the direction of the pin (input or output)
    if (mode == INPUT) {
        GPIOPinTypeGPIOInput(port, (1 << bit));
    }
    else if (mode == OUTPUT) {
        GPIOPinTypeGPIOOutput(port, (1 << bit));
    }
    else if (mode == INPUT_PULLUP) {
        GPIOPinTypeGPIOInput(port, (1 << bit));
        GPIOPadConfigSet(port, (1 << bit), GPIO_STRENGTH_2MA, GPIO_PIN_TYPE_STD_WPU);
    }
}

/**
 * @brief Writes a digital value to a pin.
 *
 * @param pin The pin number.
 * @param val The value to write (HIGH or LOW).
 */
void digitalWrite(uint8_t pin, uint8_t val) {
    uint32_t port = pin / 8;
    uint32_t bit = pin % 8;

    if (val == HIGH) {
        GPIOPinWrite(port, (1 << bit));
    }
    else {
        GPIOPinWrite(port, 0);
    }
}

/**
 * @brief Reads a digital value from a pin.
 *
 * @param pin The pin number.
 *
 * @return The value of the pin (HIGH or LOW).
 */
int digitalRead(uint8_t pin) {
    uint32_t port = pin / 8;
    uint32_t bit = pin % 8;

    return (GPIOPinRead(port, (1 << bit)) == 0) ? LOW : HIGH;
}

/**
 * @brief Implements the delay function for milliseconds.
 *
 * @param ms The delay time in milliseconds.
 */
void delay(unsigned long ms) {
    while (ms > 0) {
        delayMicroseconds(1000);
        ms--;
    }
}

/**
 * @brief Implements the delay function for microseconds.
 *
 * @param us The delay time in microseconds.
 */
void delayMicroseconds(unsigned int us) {
    timer_waitMicros(us);
}

/**
 * @brief Retrieves the number of milliseconds passed since the start of the program.
 *
 * @return The number of milliseconds elapsed.
 */
unsigned long millis(void) {
    return timer_getMillis();
}

/**
 * @brief Retrieves the number of microseconds passed since the start of the program.
 *
 * @return The number of microseconds elapsed.
 */
unsigned long micros(void) {
    return timer_getMicros();
}
