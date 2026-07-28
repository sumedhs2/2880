
#include "AutoDrive.h"
#include <stdio.h>
#include "Timer.h"
#include "lcd.h"
#include "movement.h"
#include "scan.h"
#include "ping.h"
#include "servo.h"
#include "uart-interrupt.h"

extern double robot_global_x;
extern double robot_global_y;
extern double robot_global_heading_degrees;


extern int object_angle_array[180];
extern float object_distance_array[180];
extern double object_width_array[180];



extern volatile bool robot_stuck;
extern volatile bool bump_stuck;



#define GRID_SIZE_X 50
#define GRID_SIZE_Y 50
#define CELL_SIZE_CM 10.0f
#define GRID_ORIGIN_OFFSET_X_CELLS (GRID_SIZE_X / 2)
#define GRID_ORIGIN_OFFSET_Y_CELLS (GRID_SIZE_Y / 2)

#define CELL_UNEXPLORED 0
#define CELL_EMPTY_EXPLORED 1
#define CELL_OBSTACLE 2
#define CELL_VISITED_ROBOT 6

uint8_t exploration_grid[GRID_SIZE_X][GRID_SIZE_Y];
static float s_prev_robot_x = 0.0f, s_prev_robot_y = 0.0f;


#define FULL_SCAN_START_ANGLE 0
#define FULL_SCAN_END_ANGLE 180
#define SCAN_AVG_WIDTH_PARAM 3

#define CRITICAL_DISTANCE_CM 16.0
#define CAUTION_DISTANCE_CM 30.0
#define SAFE_DISTANCE_CM 80.0

#define FORWARD_INCREMENT_NORMAL_MM 200.0
#define FORWARD_INCREMENT_CAUTIOUS_MM 65.0

#define BACKUP_DISTANCE_MM 50.0
#define AVOIDANCE_TURN_DEG 15.0
#define RECOVERY_TURN_DEG_1 60.0
#define RECOVERY_TURN_DEG_2 120.0
#define ALIGN_TURN_THRESHOLD_DEG 8.0

#define PING_FORWARD_ANGLE 90
#define PING_SAMPLES_FOR_PATH 2
#define PING_SAMPLES_FOR_DOCK_SCAN 3


#define W_DIST 1.0f
#define W_UNEXPLORED 80.0f
#define W_EMPTY_EXPLORED 25.0f
#define W_VISITED_ROBOT -120.0f
#define W_OBSTACLE_GRID -400.0f
#define W_TURN_EFFORT 0.4f


#define DOCK_IR_GREEN_BUOY 164
#define DOCK_IR_RED_BUOY 168
#define DOCK_IR_FORCE_FIELD 161

#define MIN_OMNI_IR_FOR_DOCK_CONSIDERATION 160

#define PILLAR_EXPECTED_WIDTH_MIN_CM 3.0
#define PILLAR_EXPECTED_WIDTH_MAX_CM 18.0
#define PILLAR_MAX_DISTANCE_CM 120.0
#define PILLAR_MIN_DISTANCE_CM 20.0
#define EXPECTED_PILLAR_SEPARATION_CM 25.0
#define PILLAR_SEPARATION_TOLERANCE_CM 12.0
#define PILLAR_MAX_DISTANCE_DIFFERENCE_CM 15.0

#define SCAN_FOR_PILLARS_START_ANGLE 0
#define SCAN_FOR_PILLARS_END_ANGLE 180
#define SCAN_FOR_PILLARS_AVG_WIDTH_PARAM 3



typedef enum {
    ROBOT_STATE_INIT,
    ROBOT_STATE_SCANNING,
    ROBOT_STATE_EVALUATING_SCAN,
    ROBOT_STATE_ALIGNING_TO_PATH,
    ROBOT_STATE_MOVING_FORWARD,
    ROBOT_STATE_PERFORMING_AVOIDANCE,
    ROBOT_STATE_RECOVERING,
    ROBOT_STATE_SEARCHING_FOR_DOCK,
    ROBOT_STATE_APPROACHING_DOCK
} RobotState_t;

static RobotState_t current_robot_state = ROBOT_STATE_INIT;


static int s_num_detected_objects = 0;
static int s_best_opening_angle_deg = PING_FORWARD_ANGLE;
static float s_best_opening_distance_cm = 0.0;
static bool s_critical_obstacle_directly_ahead = false;
static int s_recovery_attempts = 0;
static DockLocationInfo_t s_found_dock_info;


static void initialize_exploration_grid(void);
static bool world_to_grid_coords(float world_x_cm, float world_y_cm, int *grid_x, int *grid_y);
static void mark_grid_cell(int grid_x, int grid_y, uint8_t status);
static void update_grid_with_scan_results(void);
static void mark_robot_path_on_grid(float prev_x, float prev_y, float current_x, float current_y);
static void analyze_scan_for_exploration_path(void);
static bool checkForDockIRSignal_Omni_Detailed(oi_t *sensor_data);




static void initialize_exploration_grid(void) {
    int r, c; // C-style declaration
    for (r = 0; r < GRID_SIZE_X; r++) {
        for (c = 0; c < GRID_SIZE_Y; c++) {
            exploration_grid[r][c] = CELL_UNEXPLORED;
        }
    }
}

static bool world_to_grid_coords(float world_x_cm, float world_y_cm, int *grid_x, int *grid_y) {
    *grid_x = (int)floor(world_x_cm / CELL_SIZE_CM) + GRID_ORIGIN_OFFSET_X_CELLS;
    *grid_y = (int)floor(world_y_cm / CELL_SIZE_CM) + GRID_ORIGIN_OFFSET_Y_CELLS;
    return (*grid_x >= 0 && *grid_x < GRID_SIZE_X && *grid_y >= 0 && *grid_y < GRID_SIZE_Y);
}

static void mark_grid_cell(int grid_x, int grid_y, uint8_t status) {
    if (grid_x >= 0 && grid_x < GRID_SIZE_X && grid_y >= 0 && grid_y < GRID_SIZE_Y) {
        if (status == CELL_OBSTACLE || exploration_grid[grid_x][grid_y] != CELL_OBSTACLE) {
            if (status == CELL_VISITED_ROBOT && exploration_grid[grid_x][grid_y] < CELL_VISITED_ROBOT) { // Allow upgrading to visited
                 exploration_grid[grid_x][grid_y] = CELL_VISITED_ROBOT;
            } else if (exploration_grid[grid_x][grid_y] != CELL_VISITED_ROBOT) { // Don't downgrade visited to empty
                 exploration_grid[grid_x][grid_y] = status;
            }
        }
    }
}

static void update_grid_with_scan_results(void) {
    int gx, gy;
    int i;
    //char dbg_buf[100];

    for (i = 0; i < s_num_detected_objects; i++) {
        if (object_distance_array[i] <= 0 || object_width_array[i] == -1.0) continue;

        float object_angle_rad_from_robot_front = (90.0f - object_angle_array[i]) * M_PI / 180.0f;
        float robot_heading_rad = robot_global_heading_degrees * M_PI / 180.0f;
        float object_world_angle_rad = robot_heading_rad + object_angle_rad_from_robot_front;
        float object_world_x_cm = robot_global_x + object_distance_array[i] * cos(object_world_angle_rad);
        float object_world_y_cm = robot_global_y + object_distance_array[i] * sin(object_world_angle_rad);

        if (world_to_grid_coords(object_world_x_cm, object_world_y_cm, &gx, &gy)) {
            mark_grid_cell(gx, gy, CELL_OBSTACLE);
            //sprintf(dbg_buf, "GRID: Obstacle @ (%d,%d) from obj %d\r\n", gx, gy, i);
            //uart_sendStr(dbg_buf);
        }
    }
}

static void mark_robot_path_on_grid(float prev_x, float prev_y, float current_x, float current_y) {
    int gx_curr, gy_curr;
    int i_path; // C-style

    if (world_to_grid_coords(current_x, current_y, &gx_curr, &gy_curr)) {
        if (exploration_grid[gx_curr][gy_curr] != CELL_OBSTACLE) {
             mark_grid_cell(gx_curr, gy_curr, CELL_VISITED_ROBOT);
        }
    }


    int steps = 5;
    for (i_path = 1; i_path < steps; ++i_path) {
        float t = (float)i_path / steps;
        float intermediate_x = prev_x + t * (current_x - prev_x);
        float intermediate_y = prev_y + t * (current_y - prev_y);
        if (world_to_grid_coords(intermediate_x, intermediate_y, &gx_curr, &gy_curr)) {
            if (exploration_grid[gx_curr][gy_curr] == CELL_UNEXPLORED) {
                mark_grid_cell(gx_curr, gy_curr, CELL_EMPTY_EXPLORED);
            }
        }
    }
}


static void analyze_scan_for_exploration_path(void) {
    s_critical_obstacle_directly_ahead = false;
    float closest_critical_dist = 999.0f;
    int i_loop, j_loop;

    for (i_loop = 0; i_loop < s_num_detected_objects; i_loop++) {
        if (object_angle_array[i_loop] >= (PING_FORWARD_ANGLE - 20) && object_angle_array[i_loop] <= (PING_FORWARD_ANGLE + 20)) {
            if (object_distance_array[i_loop] > 0 && object_distance_array[i_loop] < CRITICAL_DISTANCE_CM) {
                s_critical_obstacle_directly_ahead = true;
                if (object_distance_array[i_loop] < closest_critical_dist) {
                    closest_critical_dist = object_distance_array[i_loop];
                }
            }
        }
    }

    if (s_critical_obstacle_directly_ahead) {
        uart_sendStr("AUTODRIVE: Critical obstacle directly ahead!\r\n");
        s_best_opening_angle_deg = -1;
        s_best_opening_distance_cm = closest_critical_dist;
        return;
    }

    int candidate_angles[] = {PING_FORWARD_ANGLE, PING_FORWARD_ANGLE - 30, PING_FORWARD_ANGLE + 30,
                              PING_FORWARD_ANGLE - 60, PING_FORWARD_ANGLE + 60,
                              PING_FORWARD_ANGLE - 85, PING_FORWARD_ANGLE + 85}; // Near full left/right
    int num_candidates = sizeof(candidate_angles) / sizeof(candidate_angles[0]);
    float candidate_distances[num_candidates];
    float candidate_scores[num_candidates];

    for (i_loop = 0; i_loop < num_candidates; i_loop++) {
        if (candidate_angles[i_loop] < 0) candidate_angles[i_loop] = 0;
        if (candidate_angles[i_loop] > 180) candidate_angles[i_loop] = 180;
    }

    // uart_sendStr("AUTODRIVE: PINGing candidate angles (grid aware):\r\n");
    for (i_loop = 0; i_loop < num_candidates; i_loop++) {
        int angle_to_check = candidate_angles[i_loop];
        candidate_distances[i_loop] = 0;
        candidate_scores[i_loop] = -1e9f;

        bool path_obstructed_by_scan_object = false;
        for (j_loop = 0; j_loop < s_num_detected_objects; j_loop++) {
            if (abs(object_angle_array[j_loop] - angle_to_check) < 20 && // Wider tolerance for scan object check
                object_distance_array[j_loop] > 0 &&
                object_distance_array[j_loop] < (CAUTION_DISTANCE_CM - 5.0f)) {
                path_obstructed_by_scan_object = true;
                candidate_distances[i_loop] = object_distance_array[j_loop];
                break;
            }
        }

        if (!path_obstructed_by_scan_object) {
            servo_move(angle_to_check);
            timer_waitMillis(180); // Slightly reduced servo settle time
            candidate_distances[i_loop] = ping_Avg(angle_to_check, PING_SAMPLES_FOR_PATH);
        }

        // Score the path
        if (candidate_distances[i_loop] > (CRITICAL_DISTANCE_CM - 7.0f)) { // Only score if not immediately critical
            candidate_scores[i_loop] = W_DIST * candidate_distances[i_loop];

            float check_dist_cm = (candidate_distances[i_loop] < CELL_SIZE_CM * 3.0f) ? candidate_distances[i_loop] * 0.6f : CELL_SIZE_CM * 2.5f;
            float angle_rad_from_robot_front = (90.0f - angle_to_check) * M_PI / 180.0f;
            float robot_heading_rad = robot_global_heading_degrees * M_PI / 180.0f;
            float target_world_angle_rad = robot_heading_rad + angle_rad_from_robot_front;
            float target_world_x_cm = robot_global_x + check_dist_cm * cos(target_world_angle_rad);
            float target_world_y_cm = robot_global_y + check_dist_cm * sin(target_world_angle_rad);

            int gx, gy;
            if (world_to_grid_coords(target_world_x_cm, target_world_y_cm, &gx, &gy)) {
                uint8_t cell_stat = exploration_grid[gx][gy];
                if (cell_stat == CELL_UNEXPLORED) candidate_scores[i_loop] += W_UNEXPLORED;
                else if (cell_stat == CELL_EMPTY_EXPLORED) candidate_scores[i_loop] += W_EMPTY_EXPLORED;
                else if (cell_stat == CELL_VISITED_ROBOT) candidate_scores[i_loop] += W_VISITED_ROBOT; // W_VISITED is negative
                else if (cell_stat == CELL_OBSTACLE) candidate_scores[i_loop] += W_OBSTACLE_GRID;   // W_OBSTACLE is very negative
            }
            int turn_needed_deg = abs(angle_to_check - PING_FORWARD_ANGLE);
            candidate_scores[i_loop] -= W_TURN_EFFORT * turn_needed_deg;
        } else {
            candidate_scores[i_loop] = -1e9f; // Mark as highly undesirable
            if(candidate_distances[i_loop] > 0) { // if it was a valid PING but too close
                 candidate_scores[i_loop] += W_OBSTACLE_GRID;
            }
        }
    }
    servo_move(PING_FORWARD_ANGLE);
    timer_waitMillis(180);

    float max_score = -1e8f;
    s_best_opening_angle_deg = -1;
    s_best_opening_distance_cm = 0.0f;

    for (i_loop = 0; i_loop < num_candidates; i_loop++) {
        if (candidate_scores[i_loop] > max_score) {
            max_score = candidate_scores[i_loop];
            s_best_opening_angle_deg = candidate_angles[i_loop];
            s_best_opening_distance_cm = candidate_distances[i_loop];
        }
    }

    if (s_best_opening_angle_deg == -1 || s_best_opening_distance_cm < (CRITICAL_DISTANCE_CM - 5.0f) ) { // If best is still bad
        uart_sendStr("AUTODRIVE: No suitable exploration path found.\r\n");
        s_best_opening_angle_deg = -1;
    } else {
        // char dbg_buf[100];
        // sprintf(dbg_buf, "AUTODRIVE: Best path: D:%.1fcm @ A:%d (Score:%.1f)\r\n", s_best_opening_distance_cm, s_best_opening_angle_deg, max_score);
        // uart_sendStr(dbg_buf);
    }
}


// --- Docking Related Functions ---
static bool checkForDockIRSignal_Omni_Detailed(oi_t *sensor_data) {

    unsigned char ir_omni = sensor_data->infraredCharOmni;
    //char dbg_ir[50];
    //sprintf(dbg_ir, "IR_OMNI_CHECK_VAL: %d\r\n", ir_omni);
    //uart_sendStr(dbg_ir);

    switch (ir_omni) {
        case DOCK_IR_GREEN_BUOY:                // 164
        case DOCK_IR_RED_BUOY:                  // 168
        case DOCK_IR_FORCE_FIELD:               // 161
        case (DOCK_IR_GREEN_BUOY | DOCK_IR_FORCE_FIELD):

        case (DOCK_IR_RED_BUOY | DOCK_IR_FORCE_FIELD):   // 169

        case (DOCK_IR_RED_BUOY | DOCK_IR_GREEN_BUOY):    // 172

        case (DOCK_IR_RED_BUOY | DOCK_IR_GREEN_BUOY | DOCK_IR_FORCE_FIELD): // 173

            uart_sendStr("DOCK_IR: Dock-specific Omni IR signal detected.\r\n");
            return true;
        default:
            if (ir_omni >= MIN_OMNI_IR_FOR_DOCK_CONSIDERATION && ir_omni !=0 ) { // General check for any strong signal
                 uart_sendStr("DOCK_IR: General strong Omni IR (non-specific dock signal).\r\n");
                 return true;
            }
            return false;
    }
}

static inline float priv_scan_angle_to_math_rad(int scan_angle_deg) {
    return (90.0f - scan_angle_deg) * M_PI / 180.0f;
}

DockLocationInfo_t find_dock_with_pillars(oi_t *sensor_data, oi_t *self_for_commands) {
    DockLocationInfo_t dock_info;
    dock_info.found = false;
    dock_info.pillar1_scan_idx = -1;
    dock_info.pillar2_scan_idx = -1;
    int i_obj, j_obj; // C-style loop vars


    if (!checkForDockIRSignal_Omni_Detailed(sensor_data)) {
        uart_sendStr("FIND_DOCK: No compelling Omni IR signal found for dock.\r\n");

    }

    // Step 2: Perform Scan
    uart_sendStr("FIND_DOCK: Starting cy_scan for pillars...\r\n");
    int num_scan_obj = cy_scan(SCAN_FOR_PILLARS_START_ANGLE,
                               SCAN_FOR_PILLARS_END_ANGLE,
                               SCAN_FOR_PILLARS_AVG_WIDTH_PARAM);

    if (num_scan_obj < 2) {
        uart_sendStr("FIND_DOCK: Not enough objects for pillar pair.\r\n");
        return dock_info;
    }


    for (i_obj = 0; i_obj < num_scan_obj; i_obj++) {
        if (object_distance_array[i_obj] < PILLAR_MIN_DISTANCE_CM || object_distance_array[i_obj] > PILLAR_MAX_DISTANCE_CM ||
            object_width_array[i_obj] < PILLAR_EXPECTED_WIDTH_MIN_CM || object_width_array[i_obj] > PILLAR_EXPECTED_WIDTH_MAX_CM ||
            object_width_array[i_obj] == -1.0) {
            continue;
        }

        for (j_obj = i_obj + 1; j_obj < num_scan_obj; j_obj++) {
            if (object_distance_array[j_obj] < PILLAR_MIN_DISTANCE_CM || object_distance_array[j_obj] > PILLAR_MAX_DISTANCE_CM ||
                object_width_array[j_obj] < PILLAR_EXPECTED_WIDTH_MIN_CM || object_width_array[j_obj] > PILLAR_EXPECTED_WIDTH_MAX_CM ||
                object_width_array[j_obj] == -1.0) {
                continue;
            }

            if (fabs(object_distance_array[i_obj] - object_distance_array[j_obj]) > PILLAR_MAX_DISTANCE_DIFFERENCE_CM) {
                continue;
            }

            float angle1_rad_math = priv_scan_angle_to_math_rad(object_angle_array[i_obj]);
            float x1 = object_distance_array[i_obj] * cos(angle1_rad_math);
            float y1 = object_distance_array[i_obj] * sin(angle1_rad_math);

            float angle2_rad_math = priv_scan_angle_to_math_rad(object_angle_array[j_obj]);
            float x2 = object_distance_array[j_obj] * cos(angle2_rad_math);
            float y2 = object_distance_array[j_obj] * sin(angle2_rad_math);

            float dx = x1 - x2;
            float dy = y1 - y2;
            float actual_separation = sqrt(dx * dx + dy * dy);

            if (actual_separation >= (EXPECTED_PILLAR_SEPARATION_CM - PILLAR_SEPARATION_TOLERANCE_CM) &&
                actual_separation <= (EXPECTED_PILLAR_SEPARATION_CM + PILLAR_SEPARATION_TOLERANCE_CM)) {


                bool force_field_detected = sensor_data->virtualWall;

                if (checkForDockIRSignal_Omni_Detailed(sensor_data) || force_field_detected) {
                    float mid_x = (x1 + x2) / 2.0f;
                    float mid_y = (y1 + y2) / 2.0f;

                    dock_info.found = true;
                    dock_info.distance_to_midpoint_cm = sqrt(mid_x * mid_x + mid_y * mid_y);
                    dock_info.center_angle_deg = atan2(mid_y, mid_x) * 180.0f / M_PI;
                    dock_info.pillar1_scan_idx = i_obj;
                    dock_info.pillar2_scan_idx = j_obj;
                    dock_info.actual_separation_cm = actual_separation;

                    char found_msg[120];
                    sprintf(found_msg, "DOCK CANDIDATE! Mid D:%.1f A:%.1f. Pillars %d&%d. IR_Omni:%d VWall:%d\r\n",
                            dock_info.distance_to_midpoint_cm, dock_info.center_angle_deg, i_obj, j_obj,
                            sensor_data->infraredCharOmni, sensor_data->virtualWall);
                    uart_sendStr(found_msg);
                    return dock_info;
                }
            }
        }
    }
    uart_sendStr("FIND_DOCK: No suitable pillar pair found.\r\n");
    return dock_info;
}



void autonomous_mode_init(void) { // Public init function
    current_robot_state = ROBOT_STATE_INIT;
    initialize_exploration_grid();
    servo_move(PING_FORWARD_ANGLE);
    timer_waitMillis(300);
    s_prev_robot_x = robot_global_x; // Initialize prev pose for path marking
    s_prev_robot_y = robot_global_y;
    uart_sendStr("Autonomous Mode Initialized. Grid Cleared.\r\n");
}

void autonomous_mode_step_controller(oi_t *sensor_data, oi_t *self_for_commands) {
    char lcd_buf[33];
    int angle_diff_local;



    switch (current_robot_state) {
        case ROBOT_STATE_INIT:
            lcd_printf("State: INIT");
            uart_sendStr("STATE: INIT\r\n");
            s_recovery_attempts = 0;
            robot_stuck = false;
            bump_stuck = false;
            s_prev_robot_x = robot_global_x;
            s_prev_robot_y = robot_global_y;
            mark_robot_path_on_grid(s_prev_robot_x, s_prev_robot_y, robot_global_x, robot_global_y);
            current_robot_state = ROBOT_STATE_SCANNING;
            break;

        case ROBOT_STATE_SCANNING:
            lcd_printf("State: SCANNING");
            uart_sendStr("STATE: SCANNING\r\n");
            s_num_detected_objects = cy_scan(FULL_SCAN_START_ANGLE, FULL_SCAN_END_ANGLE, SCAN_AVG_WIDTH_PARAM);
            update_grid_with_scan_results();
            current_robot_state = ROBOT_STATE_EVALUATING_SCAN;
            break;

        case ROBOT_STATE_EVALUATING_SCAN:
            lcd_printf("State: EVALUATING");
            uart_sendStr("STATE: EVALUATING_SCAN\r\n");
            analyze_scan_for_exploration_path();


            if (s_critical_obstacle_directly_ahead) {
                current_robot_state = ROBOT_STATE_PERFORMING_AVOIDANCE;
            }


            // If not critical and a good exploration path exists:
            else if (s_best_opening_angle_deg != -1 && s_best_opening_distance_cm >= CAUTION_DISTANCE_CM) {
                current_robot_state = ROBOT_STATE_ALIGNING_TO_PATH;
            }
            // If no good exploration path, or best path is too risky/close (but not critical direct)
            else {
                current_robot_state = ROBOT_STATE_PERFORMING_AVOIDANCE; // Default to avoidance
            }
            break;

        case ROBOT_STATE_ALIGNING_TO_PATH:
            sprintf(lcd_buf, "State: ALIGNING\nTarget Ang: %d", s_best_opening_angle_deg);
            lcd_puts(lcd_buf);
            uart_sendStr("STATE: ALIGNING_TO_PATH\r\n");

            angle_diff_local = s_best_opening_angle_deg - PING_FORWARD_ANGLE;
            if (abs(angle_diff_local) > ALIGN_TURN_THRESHOLD_DEG) {
                if (angle_diff_local < 0) { turn_right(sensor_data, -angle_diff_local); }
                else { turn_left(sensor_data, angle_diff_local); }
                mark_robot_path_on_grid(s_prev_robot_x, s_prev_robot_y, robot_global_x, robot_global_y);
                s_prev_robot_x = robot_global_x; s_prev_robot_y = robot_global_y;
            }
            robot_stuck = false; bump_stuck = false;
            current_robot_state = ROBOT_STATE_MOVING_FORWARD;
            break;

        case ROBOT_STATE_MOVING_FORWARD:
            sprintf(lcd_buf, "State: MOVING_FWD\nPath D:%.1fcm", s_best_opening_distance_cm);
            lcd_puts(lcd_buf);
            uart_sendStr("STATE: MOVING_FORWARD\r\n");

            float move_dist_mm = FORWARD_INCREMENT_NORMAL_MM;
            if (s_best_opening_distance_cm < SAFE_DISTANCE_CM && s_best_opening_distance_cm >= CAUTION_DISTANCE_CM) {
                move_dist_mm = FORWARD_INCREMENT_CAUTIOUS_MM;
            } else if (s_best_opening_distance_cm < CAUTION_DISTANCE_CM && s_best_opening_distance_cm > 0){ // Could be result of grid penalty
                move_dist_mm = FORWARD_INCREMENT_CAUTIOUS_MM / 1.5f;
                if(move_dist_mm < 20.0f) move_dist_mm = 20.0f; // Min sensible move
            }


            bump_forward(sensor_data, move_dist_mm, self_for_commands);
            mark_robot_path_on_grid(s_prev_robot_x, s_prev_robot_y, robot_global_x, robot_global_y);
            s_prev_robot_x = robot_global_x; s_prev_robot_y = robot_global_y;

            if (robot_stuck || bump_stuck) {
                current_robot_state = ROBOT_STATE_RECOVERING;
            } else {
                s_recovery_attempts = 0;
                current_robot_state = ROBOT_STATE_SCANNING;
            }
            break;

        case ROBOT_STATE_PERFORMING_AVOIDANCE:
            sprintf(lcd_buf, "AVOID:Crit:%d BestA:%d", s_critical_obstacle_directly_ahead, s_best_opening_angle_deg);
            lcd_puts(lcd_buf);
            uart_sendStr("STATE: PERFORMING_AVOIDANCE\r\n");

            oi_setWheels(0, 0);
            move_backward(sensor_data, BACKUP_DISTANCE_MM);
            mark_robot_path_on_grid(s_prev_robot_x, s_prev_robot_y, robot_global_x, robot_global_y);
            s_prev_robot_x = robot_global_x; s_prev_robot_y = robot_global_y;


            if (!s_critical_obstacle_directly_ahead && s_best_opening_angle_deg != -1) {
                angle_diff_local = s_best_opening_angle_deg - PING_FORWARD_ANGLE;
                 uart_sendStr("  Avoid: Turning towards calculated best opening.\r\n");
                if (abs(angle_diff_local) > ALIGN_TURN_THRESHOLD_DEG) {
                     if (angle_diff_local < 0) { turn_right(sensor_data, -angle_diff_local); }
                     else { turn_left(sensor_data, angle_diff_local); }
                } else { turn_left(sensor_data, AVOIDANCE_TURN_DEG); } // Fallback if angle too small
            } else { // Critically blocked or no path from analysis, use grid-influenced default turn
                int gx_left, gy_left, gx_right, gy_right;
                uint8_t status_left = CELL_OBSTACLE, status_right = CELL_OBSTACLE;
                float turn_check_dist_cm = CELL_SIZE_CM * 2.5f;
                float robot_h_rad = robot_global_heading_degrees * M_PI / 180.0f;

                float angle_rad_l_world = robot_h_rad + (AVOIDANCE_TURN_DEG * M_PI / 180.0f);
                if (world_to_grid_coords(robot_global_x + turn_check_dist_cm * cos(angle_rad_l_world), robot_global_y + turn_check_dist_cm * sin(angle_rad_l_world), &gx_left, &gy_left)) {
                    status_left = exploration_grid[gx_left][gy_left];
                }
                float angle_rad_r_world = robot_h_rad - (AVOIDANCE_TURN_DEG * M_PI / 180.0f);
                 if (world_to_grid_coords(robot_global_x + turn_check_dist_cm * cos(angle_rad_r_world), robot_global_y + turn_check_dist_cm * sin(angle_rad_r_world), &gx_right, &gy_right)) {
                    status_right = exploration_grid[gx_right][gy_right];
                }


                if (status_left <= CELL_EMPTY_EXPLORED && (status_right > CELL_EMPTY_EXPLORED || status_right == CELL_UNEXPLORED && status_left != CELL_UNEXPLORED )) {
                    turn_left(sensor_data, AVOIDANCE_TURN_DEG); // Prefer left if clearer or more unexplored
                } else if (status_right <= CELL_EMPTY_EXPLORED) {
                    turn_right(sensor_data, AVOIDANCE_TURN_DEG); // Try right if clearer
                } else { turn_left(sensor_data, AVOIDANCE_TURN_DEG); } // Fallback
            }
            mark_robot_path_on_grid(s_prev_robot_x, s_prev_robot_y, robot_global_x, robot_global_y);
            s_prev_robot_x = robot_global_x; s_prev_robot_y = robot_global_y;
            robot_stuck = false; bump_stuck = false;
            s_recovery_attempts = 0;
            current_robot_state = ROBOT_STATE_SCANNING;
            break;

        case ROBOT_STATE_RECOVERING:
            lcd_printf("State: RECOVERING");
            uart_sendStr("STATE: RECOVERING\r\n");
            if (s_recovery_attempts == 0) {
                oi_setWheels(0, 0); move_backward(sensor_data, BACKUP_DISTANCE_MM); turn_right(sensor_data, RECOVERY_TURN_DEG_1);
            } else if (s_recovery_attempts == 1) {
                oi_setWheels(0, 0); move_backward(sensor_data, BACKUP_DISTANCE_MM * 1.2f); turn_left(sensor_data, RECOVERY_TURN_DEG_2);
            } else {
                uart_sendStr("  Multiple recovery attempts failed. Halting.\r\n");
                lcd_printf("RECOVERY FAIL\nHALTED");
                oi_setWheels(0, 0);
                char received_char = uart_receive_nonblocking();
                manualDrive(received_char, sensor_data, sensor_data);

                //return; // Halt autonomous steps by not changing state back to scanning
            }
            s_recovery_attempts++;
            mark_robot_path_on_grid(s_prev_robot_x, s_prev_robot_y, robot_global_x, robot_global_y); // Mark after recovery moves
            s_prev_robot_x = robot_global_x; s_prev_robot_y = robot_global_y;
            robot_stuck = false; bump_stuck = false;
            current_robot_state = ROBOT_STATE_SCANNING;
            break;

        case ROBOT_STATE_SEARCHING_FOR_DOCK:
            lcd_printf("State: DOCK SEARCH");
            uart_sendStr("STATE: SEARCHING_FOR_DOCK\r\n");
            s_found_dock_info = find_dock_with_pillars(sensor_data, self_for_commands);
            if (s_found_dock_info.found) {
                uart_sendStr("  Dock candidate found! Transitioning to approach.\r\n");
                current_robot_state = ROBOT_STATE_APPROACHING_DOCK;
            } else {

                uart_sendStr("  Dock not found. Turning to continue search.\r\n");
                turn_left(sensor_data, 45); // Example search action
                mark_robot_path_on_grid(s_prev_robot_x, s_prev_robot_y, robot_global_x, robot_global_y);
                s_prev_robot_x = robot_global_x; s_prev_robot_y = robot_global_y;
                current_robot_state = ROBOT_STATE_SCANNING; // Could go back to general scanning or a more targeted dock search scan
            }
            break;

        case ROBOT_STATE_APPROACHING_DOCK:
             sprintf(lcd_buf, "State: DOCK APPR\nA:%.0f D:%.0f", s_found_dock_info.center_angle_deg, s_found_dock_info.distance_to_midpoint_cm);
             lcd_puts(lcd_buf);
             uart_sendStr("STATE: APPROACHING_DOCK\r\n");

            if (!s_found_dock_info.found) { // Should not happen if this state is entered correctly
                current_robot_state = ROBOT_STATE_SEARCHING_FOR_DOCK;
                break;
            }

            float angle_to_dock_center = s_found_dock_info.center_angle_deg;
            float distance_to_dock_midpoint = s_found_dock_info.distance_to_midpoint_cm;

            if (fabs(angle_to_dock_center) > ALIGN_TURN_THRESHOLD_DEG + 5.0f) { // Wider tolerance for final alignment
                uart_sendStr("  Dock Approach: Aligning.\r\n");
                if (angle_to_dock_center < 0) { turn_right(sensor_data, -angle_to_dock_center); }
                else { turn_left(sensor_data, angle_to_dock_center); }
                current_robot_state = ROBOT_STATE_SEARCHING_FOR_DOCK; // Re-confirm dock after turning
            } else if (distance_to_dock_midpoint > 20.0f) { // Approach until about 20cm
                 uart_sendStr("  Dock Approach: Moving closer.\r\n");
                // Move a fraction of the distance, or a fixed small step
                float move_step = distance_to_dock_midpoint / 3.0f;
                if (move_step > FORWARD_INCREMENT_CAUTIOUS_MM) move_step = FORWARD_INCREMENT_CAUTIOUS_MM;
                if (move_step < 20.0f) move_step = 20.0f;
                bump_forward(sensor_data, move_step, self_for_commands);
                if (robot_stuck || bump_stuck) { current_robot_state = ROBOT_STATE_RECOVERING;}
                else {current_robot_state = ROBOT_STATE_SEARCHING_FOR_DOCK;} // Re-scan and confirm
            } else {
                uart_sendStr("  Dock Approach: Close enough. Docking attempt / Final alignment.\r\n");
                lcd_printf("DOCKING!");
                oi_setWheels(0,0); // Stop

                current_robot_state = ROBOT_STATE_INIT;
            }
            mark_robot_path_on_grid(s_prev_robot_x, s_prev_robot_y, robot_global_x, robot_global_y);
            s_prev_robot_x = robot_global_x; s_prev_robot_y = robot_global_y;
            break;


        default:
            lcd_printf("State: UNKNOWN");
            uart_sendStr("STATE: UNKNOWN! Resetting to INIT.\r\n");
            current_robot_state = ROBOT_STATE_INIT;
            break;
    }
}

void manualDrive(char c, oi_t *sensor,  oi_t *self_oi_obj){
    if(c == 'w'){
       bump_forward(sensor, 40, self_oi_obj);
    }
    else if(c == 's'){
        move_backward(sensor, 40);
    }
    else if(c == 'a'){
        turn_left(sensor, 30);
    }
    else if(c == 'd'){
        turn_right(sensor, 30);
    }
    else if (c == 'q'){ // Scan
        int num_obj_manual = cy_scan(0, 180, 3);
        putty_output(num_obj_manual);
        // IRDockSignal(sensor);
    }
    else if (c=='m'){
        play_nggyu(self_oi_obj);
    }
    else if (c=='n'){
        play_aty(self_oi_obj);
    }
    // Add any other manual commands here
}

