#include "ld2410.h"
#include "Uart3.h"
#include "timer.h"
#include <string.h>


//-----------------------------------
// Circular Buffer & Frame State
//-----------------------------------
static uint8_t circular_buffer[LD2410_BUFFER_SIZE];
static uint16_t buffer_head = 0;
static uint16_t buffer_tail = 0;

static uint8_t radar_data_frame[LD2410_MAX_FRAME_LENGTH];
static uint16_t radar_data_frame_position = 0;
static bool frame_started = false;
static bool ack_frame = false;
static ld2410_error_t last_error = LD2410_OK;
static bool parse_command_frame(void);
static bool parse_data_frame(void);
//-----------------------------------
// Sensor Data & Timeout Tracking
//-----------------------------------
static ld2410_data_t sensor_data;
static uint32_t last_packet_time = 0;

//-----------------------------------
// Buffer Management
//-----------------------------------
static void add_to_buffer(uint8_t byte) {
    circular_buffer[buffer_head] = byte;
    buffer_head = (buffer_head + 1) % LD2410_BUFFER_SIZE;
    if (buffer_head == buffer_tail) {
        buffer_tail = (buffer_tail + 1) % LD2410_BUFFER_SIZE; // Overwrite oldest data
    }
}

static bool read_from_buffer(uint8_t* byte) {
    if (buffer_head == buffer_tail) return false; // Buffer empty
    *byte = circular_buffer[buffer_tail];
    buffer_tail = (buffer_tail + 1) % LD2410_BUFFER_SIZE;
    return true;
}

//-----------------------------------
// UART Interrupt Handler (Add to existing)
//-----------------------------------

//-----------------------------------
// Frame Validation
//-----------------------------------
static bool check_frame_end(void) {
    if (ack_frame) {
        return (radar_data_frame[0] == 0xFD &&
            radar_data_frame[1] == 0xFC &&
            radar_data_frame[2] == 0xFB &&
            radar_data_frame[3] == 0xFA &&
            radar_data_frame[radar_data_frame_position - 4] == 0x04 &&
            radar_data_frame[radar_data_frame_position - 3] == 0x03 &&
            radar_data_frame[radar_data_frame_position - 2] == 0x02 &&
            radar_data_frame[radar_data_frame_position - 1] == 0x01);
    }
    else {
        return (radar_data_frame[0] == 0xF4 &&
            radar_data_frame[1] == 0xF3 &&
            radar_data_frame[2] == 0xF2 &&
            radar_data_frame[3] == 0xF1 &&
            radar_data_frame[radar_data_frame_position - 4] == 0xF8 &&
            radar_data_frame[radar_data_frame_position - 3] == 0xF7 &&
            radar_data_frame[radar_data_frame_position - 2] == 0xF6 &&
            radar_data_frame[radar_data_frame_position - 1] == 0xF5);
    }
}

//-----------------------------------
// Core Read Function
//-----------------------------------
bool ld2410_read(void) {
    uint8_t byte;
    while (read_from_buffer(~byte)) {
        if (!frame_started) {
            // Start new frame on header bytes
            if (byte == 0xF4 || byte == 0xFD) {
                radar_data_frame[0] = byte;
                radar_data_frame_position = 1;
                frame_started = true;
                ack_frame = (byte == 0xFD);
            }
        }
        else {
            // Accumulate frame data
            radar_data_frame[radar_data_frame_position++] = byte;

            // Check for complete frame
            if (radar_data_frame_position >= 8 && check_frame_end()) {
                frame_started = false;
                last_packet_time = timer_getMillis();

                if (ack_frame) {
                    return parse_command_frame(); // Batch 2
                }
                else {
                    return parse_data_frame();     // Batch 2
                }
            }
        }
    }
    return false;
}

//-----------------------------------
// Data Frame Parsing (Simplified)
//-----------------------------------
static bool parse_data_frame(void) {
    uint16_t data_length = radar_data_frame[4] | (radar_data_frame[5] << 8);

    // Validate frame structure
    if (radar_data_frame_position != data_length + 10) return false;
    if (radar_data_frame[6] != 0x02 || radar_data_frame[7] != 0xAA) return false;

    // Extract target data
    sensor_data.target_type = radar_data_frame[8];
    sensor_data.stationary_target_distance = *(uint16_t*)(&radar_data_frame[9]);
    sensor_data.moving_target_distance = *(uint16_t*)(&radar_data_frame[15]);
    sensor_data.stationary_target_energy = radar_data_frame[14];
    sensor_data.moving_target_energy = radar_data_frame[11];

    return true;
}

//-----------------------------------
// Public API Functions
//-----------------------------------
void ld2410_init(void) {
    uart3_init();
    timer_init();
    memset(&sensor_data, 0, sizeof(ld2410_data_t));
}

bool ld2410_isConnected(void) {
    return (timer_getMillis() - last_packet_time) < LD2410_UART_TIMEOUT;
}
//-----------------------------------
// Command Frame Parsing
//-----------------------------------
static bool parse_command_frame(void) {
    uint16_t data_length = radar_data_frame[4] | (radar_data_frame[5] << 8);
    uint8_t ack_type = radar_data_frame[6];
    bool success = (radar_data_frame[8] == 0x00 && radar_data_frame[9] == 0x00);

    switch (ack_type) {
        //--- Enter Configuration Mode ---
    case 0xFF:
        if (data_length == 8 && success) {
            return true; // Configuration mode entered
        }
        break;

        //--- Leave Configuration Mode ---
    case 0xFE:
        if (data_length == 4 && success) {
            return true; // Configuration mode exited
        }
        break;

        //--- Firmware Version ---
    case 0xA0:
        if (data_length == 12 && success) {
            // Extract firmware version (example)
            // firmware_major = radar_data_frame[13];
            // firmware_minor = radar_data_frame[12];
            return true;
        }
        break;

        //--- Current Configuration ---
    case 0x61:
        if (data_length == 28 && success) {
            // Extract sensitivity/gate settings (example)
            // max_gate = radar_data_frame[11];
            // motion_sensitivity[0] = radar_data_frame[14];
            return true;
        }
        break;

    default:
        break;
    }
    return false;
}

//-----------------------------------
// Configuration Mode Helpers
//-----------------------------------
static void send_command_preamble(void) {
    uart_sendChar(0xFD);
    uart_sendChar(0xFC);
    uart_sendChar(0xFB);
    uart_sendChar(0xFA);
}

static void send_command_postamble(void) {
    uart_sendChar(0x04);
    uart_sendChar(0x03);
    uart_sendChar(0x02);
    uart_sendChar(0x01);
}

//-----------------------------------
// Enter/Exit Configuration Mode
//-----------------------------------
bool ld2410_enter_config_mode(void) {
    send_command_preamble();
    uart_sendChar(0x04); // Command length (4 bytes)
    uart_sendChar(0x00);
    uart_sendChar(0xFF); // Enter config command
    uart_sendChar(0x00);
    uart_sendChar(0x01); // Sub-command
    uart_sendChar(0x00);
    send_command_postamble();

    uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
    while (timer_getMillis() < timeout) {
        if (ld2410_read() && radar_data_frame[6] == 0xFF) {
            return true; // Success ACK received
        }
    }
    return false;
}

bool ld2410_exit_config_mode(void) {
    send_command_preamble();
    uart_sendChar(0x02); // Command length (2 bytes)
    uart_sendChar(0x00);
    uart_sendChar(0xFE); // Exit config command
    uart_sendChar(0x00);
    send_command_postamble();

    uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
    while (timer_getMillis() < timeout) {
        if (ld2410_read() && radar_data_frame[6] == 0xFE) {
            return true; // Success ACK received
        }
    }
    return false;
}

//-----------------------------------
// Firmware & Configuration Requests
//-----------------------------------
bool ld2410_request_firmware_version(void) {
    if (ld2410_enter_config_mode()) {
        send_command_preamble();
        uart_sendChar(0x02); // Command length (2 bytes)
        uart_sendChar(0x00);
        uart_sendChar(0xA0); // Firmware request
        uart_sendChar(0x00);
        send_command_postamble();

        uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
        while (timer_getMillis() < timeout) {
            if (ld2410_read() && radar_data_frame[6] == 0xA0) {
                ld2410_exit_config_mode();
                return true;
            }
        }
    }
    ld2410_exit_config_mode();
    return false;
}

bool ld2410_request_configuration(void) {
    if (ld2410_enter_config_mode()) {
        send_command_preamble();
        uart_sendChar(0x02); // Command length (2 bytes)
        uart_sendChar(0x00);
        uart_sendChar(0x61); // Config request
        uart_sendChar(0x00);
        send_command_postamble();

        uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
        while (timer_getMillis() < timeout) {
            if (ld2410_read() && radar_data_frame[6] == 0x61) {
                ld2410_exit_config_mode();
                return true;
            }
        }
    }
    ld2410_exit_config_mode();
    return false;
}

//-----------------------------------
// Sensitivity & Gate Settings
//-----------------------------------
bool ld2410_set_max_values(uint16_t moving_gate, uint16_t stationary_gate, uint16_t inactivity_time) {
    if (ld2410_enter_config_mode()) {
        send_command_preamble();
        uart_sendChar(0x14); // Command length (20 bytes)
        uart_sendChar(0x00);
        uart_sendChar(0x60); // Set max values command
        uart_sendChar(0x00);

        // Moving gate
        uart_sendChar(0x00); uart_sendChar(0x00);
        uart_sendChar(moving_gate & 0xFF); uart_sendChar((moving_gate >> 8) & 0xFF);
        uart_sendChar(0x00); uart_sendChar(0x00);

        // Stationary gate
        uart_sendChar(0x01); uart_sendChar(0x00);
        uart_sendChar(stationary_gate & 0xFF); uart_sendChar((stationary_gate >> 8) & 0xFF);
        uart_sendChar(0x00); uart_sendChar(0x00);

        // Inactivity timer
        uart_sendChar(0x02); uart_sendChar(0x00);
        uart_sendChar(inactivity_time & 0xFF); uart_sendChar((inactivity_time >> 8) & 0xFF);
        uart_sendChar(0x00); uart_sendChar(0x00);

        send_command_postamble();

        uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
        while (timer_getMillis() < timeout) {
            if (ld2410_read() && radar_data_frame[6] == 0x60) {
                ld2410_exit_config_mode();
                return true;
            }
        }
    }
    ld2410_exit_config_mode();
    return false;
}
//-----------------------------------
// Engineering Mode
//-----------------------------------
bool ld2410_start_engineering_mode(void) {
    if (!ld2410_enter_config_mode()) return false;

    send_command_preamble();
    uart_sendChar(0x02); // Command length (2 bytes)
    uart_sendChar(0x00);
    uart_sendChar(0x62); // Start engineering mode
    uart_sendChar(0x00);
    send_command_postamble();

    uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
    while (timer_getMillis() < timeout) {
        if (ld2410_read() && radar_data_frame[6] == 0x62) {
            return true; // Success
        }
    }
    ld2410_exit_config_mode();
    return false;
}

bool ld2410_end_engineering_mode(void) {
    send_command_preamble();
    uart_sendChar(0x02); // Command length (2 bytes)
    uart_sendChar(0x00);
    uart_sendChar(0x63); // End engineering mode
    uart_sendChar(0x00);
    send_command_postamble();

    uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
    while (timer_getMillis() < timeout) {
        if (ld2410_read() && radar_data_frame[6] == 0x63) {
            ld2410_exit_config_mode();
            return true;
        }
    }
    ld2410_exit_config_mode();
    return false;
}

//-----------------------------------
// Factory Reset & Restart
//-----------------------------------
bool ld2410_factory_reset(void) {
    if (!ld2410_enter_config_mode()) return false;

    send_command_preamble();
    uart_sendChar(0x02); // Command length (2 bytes)
    uart_sendChar(0x00);
    uart_sendChar(0xA2); // Factory reset command
    uart_sendChar(0x00);
    send_command_postamble();

    uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
    while (timer_getMillis() < timeout) {
        if (ld2410_read() && radar_data_frame[6] == 0xA2) {
            ld2410_exit_config_mode();
            return true;
        }
    }
    ld2410_exit_config_mode();
    return false;
}

bool ld2410_restart_sensor(void) {
    if (!ld2410_enter_config_mode()) return false;

    send_command_preamble();
    uart_sendChar(0x02); // Command length (2 bytes)
    uart_sendChar(0x00);
    uart_sendChar(0xA3); // Restart command
    uart_sendChar(0x00);
    send_command_postamble();

    uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
    while (timer_getMillis() < timeout) {
        if (ld2410_read() && radar_data_frame[6] == 0xA3) {
            ld2410_exit_config_mode();
            return true;
        }
    }
    ld2410_exit_config_mode();
    return false;
}

//-----------------------------------
// Sensitivity Thresholds
//-----------------------------------
bool ld2410_set_gate_sensitivity(uint8_t gate, uint8_t moving_sensitivity, uint8_t stationary_sensitivity) {
    if (gate > 8) return false; // Gate range: 0-8
    if (!ld2410_enter_config_mode()) return false;

    send_command_preamble();
    uart_sendChar(0x14); // Command length (20 bytes)
    uart_sendChar(0x00);
    uart_sendChar(0x64); // Set sensitivity command
    uart_sendChar(0x00);

    // Gate number
    uart_sendChar(0x00); uart_sendChar(0x00);
    uart_sendChar(gate); uart_sendChar(0x00);
    uart_sendChar(0x00); uart_sendChar(0x00);

    // Moving sensitivity
    uart_sendChar(0x01); uart_sendChar(0x00);
    uart_sendChar(moving_sensitivity); uart_sendChar(0x00);
    uart_sendChar(0x00); uart_sendChar(0x00);

    // Stationary sensitivity
    uart_sendChar(0x02); uart_sendChar(0x00);
    uart_sendChar(stationary_sensitivity); uart_sendChar(0x00);
    uart_sendChar(0x00); uart_sendChar(0x00);

    send_command_postamble();

    uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
    while (timer_getMillis() < timeout) {
        if (ld2410_read() && radar_data_frame[6] == 0x64) {
            ld2410_exit_config_mode();
            return true;
        }
    }
    ld2410_exit_config_mode();
    return false;
}

//-----------------------------------
// Debug Utilities (Optional)
//-----------------------------------
#ifdef LD2410_DEBUG
void ld2410_print_frame(void) {
    for (uint16_t i = 0; i < radar_data_frame_position; i++) {
        uart_sendStr("0x");
        uart_sendChar((radar_data_frame[i] >> 4) + '0'); // High nibble
        uart_sendChar((radar_data_frame[i] & 0x0F) + '0'); // Low nibble
        uart_sendChar(' ');
    }
    uart_sendChar('\r');
    uart_sendChar('\n');
}
#endif

//-----------------------------------
// Public API Extensions
//-----------------------------------
bool ld2410_is_connected(void) {
    return (timer_getMillis() - last_packet_time) < LD2410_UART_TIMEOUT;
}

uint8_t ld2410_get_moving_target_energy(void) {
    return (sensor_data.moving_target_energy > 100) ? 100 : sensor_data.moving_target_energy;
}

uint8_t ld2410_get_stationary_target_energy(void) {
    return (sensor_data.stationary_target_energy > 100) ? 100 : sensor_data.stationary_target_energy;
}
uint16_t ld2410_get_moving_target_distance(void) {
	return sensor_data.moving_target_distance;
}
uint16_t ld2410_get_stationary_target_distance(void) {
	return sensor_data.stationary_target_distance;
}
bool ld2410_is_moving_target_detected(void) {
	return sensor_data.moving_target_distance > 0;
}
bool ld2410_is_stationary_target_detected(void) {
	return sensor_data.stationary_target_distance > 0;
}
//-----------------------------------
// Multi-Gate Sensitivity Configuration
//-----------------------------------
bool ld2410_set_multigate_sensitivity(uint8_t start_gate, uint8_t end_gate,
    const uint8_t* moving_sensitivity,
    const uint8_t* stationary_sensitivity) {
    if (start_gate > 8 || end_gate > 8 || start_gate > end_gate) return false;
    if (!ld2410_enter_config_mode()) return false;

    uint8_t num_gates = end_gate - start_gate + 1;
    uint8_t cmd_length = 4 + (num_gates * 4); // 4 bytes per gate

    send_command_preamble();
    uart_sendChar(cmd_length);       // Total command length
    uart_sendChar(0x00);
    uart_sendChar(0x64);             // Sensitivity command
    uart_sendChar(0x00);
    uint8_t gate=0;
    // Send sensitivity for each gate
    for (gate = start_gate; gate <= end_gate; gate++) {
        uart_sendChar(0x00);         // Gate command (low byte)
        uart_sendChar(0x00);
        uart_sendChar(gate);         // Gate number
        uart_sendChar(0x00);

        uart_sendChar(0x01);         // Moving sensitivity command (low byte)
        uart_sendChar(0x00);
        uart_sendChar(moving_sensitivity[gate - start_gate]); // Value
        uart_sendChar(0x00);

        uart_sendChar(0x02);         // Stationary sensitivity command (low byte)
        uart_sendChar(0x00);
        uart_sendChar(stationary_sensitivity[gate - start_gate]); // Value
        uart_sendChar(0x00);
    }

    send_command_postamble();

    // Wait for ACK
    uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
    while (timer_getMillis() < timeout) {
        if (ld2410_read() && radar_data_frame[6] == 0x64) {
            ld2410_exit_config_mode();
            return true;
        }
    }
    ld2410_exit_config_mode();
    return false;
}

//-----------------------------------
// Frame Validation (CRC-16 Optional)
//-----------------------------------
#ifdef LD2410_USE_CRC
static uint16_t crc16(const uint8_t* data, uint16_t length) {
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < length; i++) {
        crc ^= data[i];
        for (uint8_t j = 0; j < 8; j++) {
            if (crc & 0x0001) {
                crc = (crc >> 1) ^ 0xA001;
            }
            else {
                crc >>= 1;
            }
        }
    }
    return crc;
}

static bool validate_frame_crc(void) {
    if (radar_data_frame_position < 10) return false;

    uint16_t data_length = radar_data_frame[4] | (radar_data_frame[5] << 8);
    if (radar_data_frame_position != data_length + 10) return false;

    uint16_t received_crc = (radar_data_frame[radar_data_frame_position - 6] << 8) |
        radar_data_frame[radar_data_frame_position - 5];
    uint16_t computed_crc = crc16(radar_data_frame, radar_data_frame_position - 6);

    return (received_crc == computed_crc);
}
#endif

//-----------------------------------
// Error Recovery & Timeout Handling
//-----------------------------------
static void reset_uart_state(void) {
    // Flush UART buffers
    while (UART3_FR_R & UART_FR_RXFE == 0) {
        volatile uint8_t dummy = UART3_DR_R;
    }

    // Reset frame parsing state
    frame_started = false;
    radar_data_frame_position = 0;
    buffer_head = buffer_tail = 0;
}

bool ld2410_recover_from_error(void) {
    reset_uart_state();

    // Attempt a sensor restart
    if (ld2410_restart_sensor()) {
        timer_waitMillis(100); // Allow sensor to reboot
        return ld2410_request_configuration(); // Re-fetch config
    }
    return false;
}

//-----------------------------------
// Advanced Data Parsing (Engineering Mode)
//-----------------------------------
#ifdef LD2410_ENGINEERING_MODE
typedef struct {
    uint16_t distance;
    uint8_t moving_energy;
    uint8_t stationary_energy;
} gate_data_t;

static gate_data_t gate_energy[9]; // Gates 0-8

static bool parse_engineering_data(void) {
    if (radar_data_frame[6] != 0xAA || radar_data_frame[7] != 0x55) return false;

    uint8_t data_pos = 8;
    for (uint8_t gate = 0; gate < 9; gate++) {
        gate_energy[gate].distance = (radar_data_frame[data_pos] << 8) | radar_data_frame[data_pos + 1];
        gate_energy[gate].moving_energy = radar_data_frame[data_pos + 2];
        gate_energy[gate].stationary_energy = radar_data_frame[data_pos + 3];
        data_pos += 4;
    }
    return true;
}
#endif

//-----------------------------------
// Public API Extensions
//-----------------------------------
bool ld2410_get_gate_energy(uint8_t gate, uint8_t* moving, uint8_t* stationary) {
    if (gate > 8) return false;
#ifdef LD2410_ENGINEERING_MODE
    * moving = gate_energy[gate].moving_energy;
    *stationary = gate_energy[gate].stationary_energy;
    return true;
#else
    return false; // Engineering mode not enabled
#endif
}

bool ld2410_set_idle_time(uint16_t seconds) {
    if (!ld2410_enter_config_mode()) return false;

    send_command_preamble();
    uart_sendChar(0x06); // Command length (6 bytes)
    uart_sendChar(0x00);
    uart_sendChar(0x60); // Max values command
    uart_sendChar(0x00);

    // Inactivity timer sub-command
    uart_sendChar(0x02); uart_sendChar(0x00);
    uart_sendChar(seconds & 0xFF); uart_sendChar((seconds >> 8) & 0xFF);
    uart_sendChar(0x00); uart_sendChar(0x00);

    send_command_postamble();

    uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
    while (timer_getMillis() < timeout) {
        if (ld2410_read() && radar_data_frame[6] == 0x60) {
            ld2410_exit_config_mode();
            return true;
        }
    }
    ld2410_exit_config_mode();
    return false;
}
//-----------------------------------
// UART-Only Motion Detection
//-----------------------------------
static volatile bool target_updated = false;

// Modified UART3 ISR to flag new data

// Non-blocking check for new data
bool ld2410_check_new_data(void) {
    if (target_updated) {
        target_updated = false;
        return ld2410_read(); // Process frame if available
    }
    return false;
}

//-----------------------------------
// UART-Only Power Management
//-----------------------------------
void ld2410_enter_low_power(void) {
    // Send sleep command to LD2410 (uses UART3 only)
    if (ld2410_enter_config_mode()) {
        send_command_preamble();
        uart_sendChar(0x02); // 2-byte command
        uart_sendChar(0x00);
        uart_sendChar(0xA4); // Hypothetical sleep command
        uart_sendChar(0x00);
        send_command_postamble();
        ld2410_exit_config_mode();
    }

    // Reduce UART3 power (keep RX active for wake-up)
    UART3_CTL_R &= ~UART_CTL_TXE; // Disable TX
}

void ld2410_wake_from_low_power(void) {
    UART3_CTL_R |= UART_CTL_TXE;  // Re-enable TX
    ld2410_restart_sensor();       // Wake sensor
}

//-----------------------------------
// Configuration Presets (UART-Only)
//-----------------------------------


bool ld2410_load_preset(ld2410_preset_t preset) {
    if (!ld2410_enter_config_mode()) return false;
    uint8_t gate=0;
    switch (preset) {
    case PRESET_HIGH_SENSITIVITY:

        // Set all gates to max sensitivity
        for ( gate = 0; gate <= 8; gate++) {
            if (!ld2410_set_gate_sensitivity(gate, 100, 100)) {
                ld2410_exit_config_mode();
                return false;
            }
        }
        break;

    case PRESET_LONG_RANGE:
        // Max gates, moderate sensitivity
        ld2410_set_max_values(8, 8, 30); // Max gates, 30s idle
        for ( gate = 0; gate <= 8; gate++) {
            uint8_t sens = (gate < 5) ? 70 : 40; // Near gates more sensitive
            if (!ld2410_set_gate_sensitivity(gate, sens, sens)) {
                ld2410_exit_config_mode();
                return false;
            }
        }
        break;

    case PRESET_LOW_POWER:
        // Reduce update rate and sensitivity
        ld2410_set_max_values(6, 6, 10); // Shorter range, 10s idle
        for ( gate = 0; gate <= 6; gate++) {
            if (!ld2410_set_gate_sensitivity(gate, 40, 40)) {
                ld2410_exit_config_mode();
                return false;
            }
        }
        break;
    }

    ld2410_exit_config_mode();
    return true;
}

//-----------------------------------
// UART-Only Debug Utilities
//-----------------------------------
#ifdef LD2410_DEBUG
void ld2410_print_status(void) {
    const char* presence = ld2410_presenceDetected() ? "YES" : "NO";
    uart_sendStr("\r\nPresence: "); uart_sendStr(presence);
    uart_sendStr(" | Moving: "); uart_sendChar(sensor_data.moving_target_distance / 100 + '0');
    uart_sendChar((sensor_data.moving_target_distance % 100) / 10 + '0');
    uart_sendStr("m Energy: "); uart_sendChar(sensor_data.moving_target_energy / 10 + '0');
    uart_sendChar(sensor_data.moving_target_energy % 10 + '0');
    uart_sendStr("%");
}
#endif
//-----------------------------------
// Doxygen Documentation (Header)
//-----------------------------------
/**
 * @file ld2410.c
 * @brief Tiva TM4C123GH6PM driver for Hi-Link LD2410 radar sensor (UART3-only)
 * @author Your Name
 * @date 2023
 * @copyright LGPL-2.1
 */

 //-----------------------------------
 // Error Code Standardization
 //-----------------------------------



const char* ld2410_get_error_str(ld2410_error_t err) {
    switch (err) {
    case LD2410_OK:          return "OK";
    case LD2410_ERR_UART:    return "UART error";
    case LD2410_ERR_TIMEOUT: return "Timeout";
    case LD2410_ERR_FRAME:   return "Invalid frame";
    case LD2410_ERR_CONFIG:  return "Config failed";
    default:                 return "Unknown error";
    }
}
/**
 * @brief Check if any target (moving or stationary) is detected
 * @return true if any target is present
 */
bool ld2410_presenceDetected(void) {
    return (sensor_data.target_type != 0);
}

/**
 * @brief Check if a stationary target is detected
 * @return true if stationary target is present
 */
bool ld2410_stationaryTargetDetected(void) {
    return ((sensor_data.target_type & 0x02) &&
           (sensor_data.stationary_target_distance > 0) &&
           (sensor_data.stationary_target_energy > 0));
}

/**
 * @brief Get distance to stationary target in centimeters
 * @return Distance in cm (0-65535)
 */
uint16_t ld2410_stationaryTargetDistance(void) {
    return sensor_data.stationary_target_distance;
}

/**
 * @brief Get energy level of stationary target
 * @return Energy level (0-100)
 */
uint8_t ld2410_stationaryTargetEnergy(void) {
    // Clamp value to 0-100 range
    return (sensor_data.stationary_target_energy > 100) ?
           100 : sensor_data.stationary_target_energy;
}

/**
 * @brief Check if a moving target is detected
 * @return true if moving target is present
 */
bool ld2410_movingTargetDetected(void) {
    return ((sensor_data.target_type & 0x01) &&
           (sensor_data.moving_target_distance > 0) &&
           (sensor_data.moving_target_energy > 0));
}

/**
 * @brief Get distance to moving target in centimeters
 * @return Distance in cm (0-65535)
 */
uint16_t ld2410_movingTargetDistance(void) {
    return sensor_data.moving_target_distance;
}

/**
 * @brief Get energy level of moving target
 * @return Energy level (0-100)
 */
uint8_t ld2410_movingTargetEnergy(void) {
    // Clamp value to 0-100 range
    return (sensor_data.moving_target_energy > 100) ?
           100 : sensor_data.moving_target_energy;
}
//-----------------------------------
// Main Integration Example
//-----------------------------------
/**
 * @brief Example usage in main.c
 * @code
 *  #include "ld2410.h"
 *
 *  int main(void) {
 *      ld2410_init();
 *      ld2410_load_preset(PRESET_LONG_RANGE);
 *
 *      while(1) {
 *          if(ld2410_check_new_data()) {
 *              if(ld2410_movingTargetDetected()) {
 *                  uint16_t dist = ld2410_movingTargetDistance();
 *                  uint8_t energy = ld2410_movingTargetEnergy();
 *                  // Your logic here
 *              }
 *          }
 *      }
 *  }
 * @endcode
 */

 //-----------------------------------
 // Final API Functions
 //-----------------------------------
 /**
  * @brief Get the last error code
  * @return ld2410_error_t
  */
ld2410_error_t ld2410_get_last_error(void) {
    return last_error;
}

/**
 * @brief Reset all sensor settings to defaults
 * @return true if successful
 */


//-----------------------------------
// UART Health Check
//-----------------------------------
/**
 * @brief Verify UART communication
 * @return true if sensor responds to version request
 */
bool ld2410_verify_connection(void) {
    bool success = ld2410_request_firmware_version();
    last_error = success ? LD2410_OK : LD2410_ERR_UART;
    return success;
}

//-----------------------------------
// Frame Timeout Handling
//-----------------------------------
static bool wait_for_ack(uint8_t expected_ack) {
    uint32_t timeout = timer_getMillis() + LD2410_UART_TIMEOUT;
    while (timer_getMillis() < timeout) {
        if (ld2410_read() && radar_data_frame[6] == expected_ack) {
            return true;
        }
    }
    last_error = LD2410_ERR_TIMEOUT;
    return false;
}

//-----------------------------------
// Complete Public API
//-----------------------------------
/**
 * @brief Get sensor firmware version (blocking)
 * @param major Pointer to store major version
 * @param minor Pointer to store minor version
 * @return true if version was retrieved
 */
bool ld2410_get_firmware_version(uint8_t* major, uint8_t* minor) {
    if (ld2410_enter_config_mode() &&
        ld2410_request_firmware_version() &&
        radar_data_frame[6] == 0xA0) {
        *major = radar_data_frame[13];
        *minor = radar_data_frame[12];
        ld2410_exit_config_mode();
        return true;
    }
    ld2410_exit_config_mode();
    return false;
}

