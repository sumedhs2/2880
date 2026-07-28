#ifndef LD2410_H
#define LD2410_H

#include <stdint.h>
#include <stdbool.h>
#include "inc/tm4c123gh6pm.h"
#include "uart-interrupt.h"
#include "timer.h"

//------------------------------
// Configuration
//------------------------------
#define LD2410_BUFFER_SIZE          256     // Circular buffer size
#define LD2410_MAX_FRAME_LENGTH     1024    // Max UART frame size
#define LD2410_UART_TIMEOUT         1000    // ms
#define LD2410_BAUDRATE            256000   // Default radar baud rate

// Optional features (uncomment to enable)
// #define LD2410_DEBUG              // Enable debug prints
// #define LD2410_USE_CRC            // Enable CRC validation
// #define LD2410_ENGINEERING_MODE   // Enable per-gate energy data

//------------------------------
// Data Structures
//------------------------------
typedef struct {
    uint8_t target_type;                   // 0=No target, 1=Moving, 2=Stationary, 3=Both
    uint16_t stationary_target_distance;    // cm
    uint8_t stationary_target_energy;      // 0-100
    uint16_t moving_target_distance;       // cm
    uint8_t moving_target_energy;          // 0-100
} ld2410_data_t;

#ifdef LD2410_ENGINEERING_MODE
typedef struct {
    uint16_t distance;                     // cm
    uint8_t moving_energy;                 // 0-100
    uint8_t stationary_energy;             // 0-100
} gate_data_t;
#endif

//------------------------------
// Error Handling
//------------------------------
typedef enum {
    LD2410_OK = 0,
    LD2410_ERR_UART,
    LD2410_ERR_TIMEOUT,
    LD2410_ERR_FRAME,
    LD2410_ERR_CONFIG
} ld2410_error_t;

//------------------------------
// Configuration Presets
//------------------------------
typedef enum {
    PRESET_HIGH_SENSITIVITY,   // Max sensitivity all gates
    PRESET_LONG_RANGE,         // Balanced for long range
    PRESET_LOW_POWER           // Reduced update rate/sensitivity
} ld2410_preset_t;

//------------------------------
// Core API Functions
//------------------------------

/**
 * @brief Initialize LD2410 radar and UART3
 */
void ld2410_init(void);

/**
 * @brief Check for new data (non-blocking)
 * @return true if new data was processed
 */
bool ld2410_check_new_data(void);

/**
 * @brief Read data (blocking)
 * @return true if valid frame received
 */
bool ld2410_read(void);

/**
 * @brief Verify UART communication
 * @return true if sensor responds
 */
bool ld2410_verify_connection(void);

//------------------------------
// Target Detection
//------------------------------
bool ld2410_presenceDetected(void);
bool ld2410_stationaryTargetDetected(void);
uint16_t ld2410_stationaryTargetDistance(void);
uint8_t ld2410_stationaryTargetEnergy(void);
bool ld2410_movingTargetDetected(void);
uint16_t ld2410_movingTargetDistance(void);
uint8_t ld2410_movingTargetEnergy(void);

//------------------------------
// Configuration Mode
//------------------------------
bool ld2410_enter_config_mode(void);
bool ld2410_exit_config_mode(void);
bool ld2410_set_max_values(uint16_t moving_gate, uint16_t stationary_gate, uint16_t inactivity_time);
bool ld2410_set_gate_sensitivity(uint8_t gate, uint8_t moving_sens, uint8_t stationary_sens);
bool ld2410_set_multigate_sensitivity(uint8_t start_gate, uint8_t end_gate,
                                    const uint8_t *moving_sens,
                                    const uint8_t *stationary_sens);
bool ld2410_load_preset(ld2410_preset_t preset);

//------------------------------
// System Control
//------------------------------
bool ld2410_factory_reset(void);
bool ld2410_restart_sensor(void);
void ld2410_enter_low_power(void);
void ld2410_wake_from_low_power(void);

//------------------------------
// Debug & Diagnostics
//------------------------------
ld2410_error_t ld2410_get_last_error(void);
const char* ld2410_get_error_str(ld2410_error_t err);
bool ld2410_get_firmware_version(uint8_t *major, uint8_t *minor);

#ifdef LD2410_ENGINEERING_MODE
bool ld2410_get_gate_energy(uint8_t gate, uint8_t *moving, uint8_t *stationary);
#endif

#ifdef LD2410_DEBUG
void ld2410_print_frame(void);
void ld2410_print_status(void);
bool parse_data_frame(void);
bool parse_command_frame(void);
void uart3_init(uint32_t baudrate);
bool wait_for_ack(uint8_t expected_ack);
#endif

#endif // LD2410_H
