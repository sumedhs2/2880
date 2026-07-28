#include <stdint.h>
#include <stdbool.h>
#include "inc/tm4c123gh6pm.h"
#include "uart-interrupt.h"
#include "Uart3.h"
#include "ld2410.h"
#include "timer.h"


// Tiva UART3 (PC6=TX, PC7=RX) - JTAG-safe
#define MONITOR_SERIAL uart_sendStr  // Redirect debug output to UART3
ld2410_data_t radar_data;             // Replaces Arduino radar object
char* itoa(uint8_t value, int base);
uint32_t lastReading = 0;
bool radarConnected = false;

void SystemInit(void) {
    // Clock setup (assuming 80MHz)
    SYSCTL_RCC_R = SYSCTL_RCC_XTAL_16MHZ | SYSCTL_RCC_OSCSRC_MAIN |
        SYSCTL_RCC_USESYSDIV | (4 << SYSCTL_RCC_SYSDIV_S);
}

void setup(void) {
    // Initialize UART3 for debug output (115200 baud)

    MONITOR_SERIAL("\nInitializing LD2410 radar...\n");

    // Initialize radar (uses UART3 by default in our driver)


    // Verify connection
    if (ld2410_verify_connection()) {
        MONITOR_SERIAL("LD2410 connected\n");

        // Get firmware version
        uint8_t major, minor;
        if (ld2410_get_firmware_version(&major, &minor)) {
            MONITOR_SERIAL("Firmware version: ");
            uart3_sendChar(major + '0');
            MONITOR_SERIAL(".");
            uart3_sendChar(minor + '0');
            MONITOR_SERIAL("\n");
        }
        radarConnected = true;
    }
    else {
        MONITOR_SERIAL("LD2410 not connected\n");
    }
}

void loop(void) {
    // Process incoming data (non-blocking)
    if (ld2410_check_new_data()) {
        uint32_t currentTime = timer_getMillis();

        if (radarConnected && (currentTime - lastReading > 1000)) {
            lastReading = currentTime;

            if (ld2410_presenceDetected()) {
                if (ld2410_stationaryTargetDetected()) {
                    MONITOR_SERIAL("Stationary target: ");
                    uart3_sendStr(itoa(ld2410_stationaryTargetDistance(), 10));
                    MONITOR_SERIAL("cm energy:");
                    uart3_sendStr(itoa(ld2410_stationaryTargetEnergy(), 10));
                    MONITOR_SERIAL(" ");
                }

                if (ld2410_movingTargetDetected()) {
                    MONITOR_SERIAL("Moving target: ");
                    uart3_sendStr(itoa(ld2410_movingTargetDistance(), 10));
                    MONITOR_SERIAL("cm energy:");
                    uart3_sendStr(itoa(ld2410_movingTargetEnergy(), 10));
                }
                MONITOR_SERIAL("\n");
            }
            else {
                MONITOR_SERIAL("No target\n");
            }
        }
    }
}

int main(void) {

    uart_interrupt_init();
       timer_init();  // Required for timing functions
       ld2410_init();
    uart_sendStr("conn");
    setup();
    while (1) {
        loop();
    }
}

// Helper function for integer to string conversion
char* itoa(uint8_t value, int base) {
    static char buf[16] = { 0 };
    char* p = buf + 15;

    do {
        *--p = "0123456789ABCDEF"[value % base];
        value /= base;
    } while (value);

    return p;
}
