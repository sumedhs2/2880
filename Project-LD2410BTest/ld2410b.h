#ifndef LD2410_TM4C_H
#define LD2410_TM4C_H

#include <stdint.h>
#include <stdbool.h>
#include "inc/tm4c123gh6pm.h"
#include "uart-interrupt.h"
#include "Timer.h"

// Buffer sizes
#define LD2410_BUFFER_SIZE 256
#define LD2410_MAX_FRAME_LENGTH 1024

typedef struct {
    uint8_t* data;
    uint16_t length;
} FrameData;

class ld2410 {
public:
    ld2410();
    ~ld2410();
    
    bool begin(uint32_t baud_rate, bool waitForRadar);
    
    bool isConnected();
    bool read();
    
    bool presenceDetected();
    bool stationaryTargetDetected();
    uint16_t stationaryTargetDistance();
    uint8_t stationaryTargetEnergy();
    bool movingTargetDetected();
    uint16_t movingTargetDistance();
    uint8_t movingTargetEnergy();
    
    // Configuration functions
    bool requestFirmwareVersion();
    bool requestCurrentConfiguration();
    bool requestRestart();
    bool requestFactoryReset();
    bool setMaxValues(uint16_t moving, uint16_t stationary, uint16_t inactivityTimer);
    bool setGateSensitivityThreshold(uint8_t gate, uint8_t moving, uint8_t stationary);
    
    FrameData getFrameData() const;
    
    // UART interrupt handler friend
    friend void UART1_Handler(void);
    
private:
    // Data variables
    uint8_t target_type_ = 0;
    uint16_t stationary_target_distance_ = 0;
    uint8_t stationary_target_energy_ = 0;
    uint16_t moving_target_distance_ = 0;
    uint8_t moving_target_energy_ = 0;
    
    // Firmware version
    uint8_t firmware_major_version = 0;
    uint8_t firmware_minor_version = 0;
    uint32_t firmware_bugfix_version = 0;
    
    // Configuration parameters
    uint8_t max_gate = 0;
    uint8_t max_moving_gate = 0;
    uint8_t max_stationary_gate = 0;
    uint8_t motion_sensitivity[9] = {0};
    uint8_t stationary_sensitivity[9] = {0};
    uint16_t sensor_idle_time = 0;
    
    // Frame parsing
    uint8_t radar_data_frame_[LD2410_MAX_FRAME_LENGTH];
    uint16_t radar_data_frame_position_ = 0;
    bool frame_started_ = false;
    bool ack_frame_ = false;
    uint32_t radar_uart_last_packet_ = 0;
    uint32_t radar_uart_last_command_ = 0;
    const uint32_t radar_uart_timeout = 2000;
    const uint32_t radar_uart_command_timeout_ = 1000;
    uint16_t last_valid_frame_length = 0;
    
    // Command response
    uint8_t latest_ack_ = 0;
    bool latest_command_success_ = false;
    
    // Circular buffer
    uint8_t circular_buffer[LD2410_BUFFER_SIZE];
    uint16_t buffer_head = 0;
    uint16_t buffer_tail = 0;
    
    // Private methods
    void add_to_buffer(uint8_t byte);
    bool read_from_buffer(uint8_t &byte);
    bool find_frame_start();
    bool check_frame_end_();
    bool read_frame_();
    bool parse_data_frame_();
    bool parse_command_frame_();
    bool read_frame_no_buffer_();
    
    void send_command_preamble_();
    void send_command_postamble_();
    bool enter_configuration_mode_();
    bool leave_configuration_mode_();
    
    // UART helper functions
    void uart_write(uint8_t data);
    bool uart_available();
    uint8_t uart_read();
    
    // Timer function
    uint32_t millis() { return timer_getMillis(); }
};

#endif // LD2410_TM4C_H