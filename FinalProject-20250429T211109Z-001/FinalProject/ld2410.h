#ifndef LD2410_H
#define LD2410_H

#include <stdint.h>
#include <stdbool.h>
#include "uart-interrupt.h"  // Your UART driver

// Sensor configuration
#define LD2410_BUFFER_SIZE      256
#define LD2410_MAX_FRAME_LENGTH 1024
#define LD2410_UART_TIMEOUT     1000  // ms

typedef struct {
    uint8_t target_type;
    uint16_t stationary_target_distance;
    uint8_t stationary_target_energy;
    uint16_t moving_target_distance;
    uint8_t moving_target_energy;
} ld2410_data_t;

void ld2410_init(void);
bool ld2410_read(void);
bool ld2410_presenceDetected(void);
bool ld2410_stationaryTargetDetected(void);
uint16_t ld2410_stationaryTargetDistance(void);
uint8_t ld2410_stationaryTargetEnergy(void);
bool ld2410_movingTargetDetected(void);
uint16_t ld2410_movingTargetDistance(void);
uint8_t ld2410_movingTargetEnergy(void);

#endif