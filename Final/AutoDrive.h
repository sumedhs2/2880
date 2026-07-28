// Filename: AutoDrive.h
#ifndef AUTODRIVE_H_
#define AUTODRIVE_H_

#include "open_interface.h" // For oi_t type
#include <stdbool.h>       // For bool type
#include <math.h>          // For M_PI, cos, sin, sqrt, atan2, fabs

// --- Structure to hold docking information ---
typedef struct {
    bool found;                     // True if dock and pillars are found
    float center_angle_deg;         // Angle from robot's front to midpoint between pillars (degrees, 0 is straight)
    float distance_to_midpoint_cm;  // Distance to midpoint between pillars (cm)
    int pillar1_scan_idx;           // Index of the first pillar in the last scan's object arrays
    int pillar2_scan_idx;           // Index of the second pillar
    float actual_separation_cm;     // Calculated actual separation between detected pillars
} DockLocationInfo_t;

// Initialization function for autonomous mode
void autonomous_mode_init(void);

// Main controller function to be called in a loop for autonomous operation
// Pass the same oi_t* for both if sensor_data is used for commands,
// or pass your specific 'self' object if it's different for commands like music.
void autonomous_mode_step_controller(oi_t *sensor_data, oi_t *self_for_commands);

// Function to find the dock and pillars (can be called by the controller)
DockLocationInfo_t find_dock_with_pillars(oi_t *sensor_data, oi_t *self_for_commands);

#endif /* AUTODRIVE_H_ */
