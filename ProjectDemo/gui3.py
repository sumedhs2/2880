import socket
import threading
import tkinter as tk
from tkinter import ttk
import time
import os
import numpy as np
import matplotlib.pyplot as plt
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
from matplotlib.gridspec import GridSpec # Import GridSpec
from mpl_toolkits.mplot3d import Axes3D
import logging
from dataclasses import dataclass, field

# --- Configuration & Constants ---
HOST_IP = "192.168.1.1"
HOST_PORT = 288
SOCKET_TIMEOUT = 50  # seconds
RECONNECT_DELAY = 5  # seconds

CMD_SCAN = "q\n"
CMD_QUIT = "quit\n"
# Movement Commands
CMD_MOVE_FORWARD = "w\n"
CMD_MOVE_BACKWARD = "s\n"
CMD_TURN_LEFT = "a\n"
CMD_TURN_RIGHT = "d\n"


MSG_END_OF_SCAN = "END"
MSG_PREFIX_ANGLE = "ANGLE"
MSG_PREFIX_IR_RAW = "IR_RAW"

FLOOR_LIMIT = 1.0
CYBOT_VIEW_RANGE = 1.0 # This is the view range around the CyBot
OBJECT_HEIGHT_3D = 0.12
RADAR_MAX_IR_STRENGTH = 4096


logging.basicConfig(level=logging.INFO, format='%(asctime)s - %(levelname)s - %(message)s')


@dataclass
class ScanPoint:
    angle: float  # Assumed relative to CyBot's front
    distance: float
    width: float

@dataclass
class IRPoint:
    angle: float
    strength: float

class NetworkClient:
    """Handles network communication with the CyBot."""
    def __init__(self, host, port, timeout):
        self.host = host
        self.port = port
        self.timeout = timeout
        self.socket = None
        self.connected = False
        self.on_connection_status_change = None
        self.on_data_received = None
        self._app_quitting_flag = False # Internal flag

    @property
    def app_quitting(self):
        return self._app_quitting_flag

    @app_quitting.setter
    def app_quitting(self, value):
        self._app_quitting_flag = value

    def connect(self):
        while not self.connected and not self.app_quitting:
            try:
                self.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
                self.socket.settimeout(self.timeout)
                self.socket.connect((self.host, self.port))
                self.connected = True
                logging.info(f"Successfully connected to CyBot at {self.host}:{self.port}")
                if self.on_connection_status_change:
                    self.on_connection_status_change(True)
                return True
            except socket.error as e:
                logging.error(f"Connection failed: {e}. Retrying in {RECONNECT_DELAY} seconds...")
                self.connected = False
                if self.on_connection_status_change:
                    self.on_connection_status_change(False)
                if self.app_quitting:
                    break
                time.sleep(RECONNECT_DELAY)
        return False

    def disconnect(self):
        if self.socket:
            try:
                self.socket.shutdown(socket.SHUT_RDWR) # Graceful shutdown
            except socket.error:
                pass # Ignore errors if already closed or not connected
            try:
                self.socket.close()
            except socket.error as e:
                logging.error(f"Error closing socket: {e}")
            finally:
                self.socket = None
                self.connected = False
                if self.on_connection_status_change:
                    self.on_connection_status_change(False)
                logging.info("Disconnected from CyBot.")

    def send_command(self, command):
        if self.connected and self.socket:
            try:
                self.socket.sendall(command.encode('utf-8'))
                logging.debug(f"Sent command: {command.strip()}")
                return True
            except socket.error as e:
                logging.error(f"Error sending command '{command.strip()}': {e}")
                self.disconnect() # Disconnect on send error
                return False
        logging.warning("Cannot send command: Not connected.")
        return False

    def start_listening(self):
        if not self.connected:
            logging.warning("Cannot start listening: Not connected.")
            return

        buffer = ""
        while self.connected and self.socket and not self.app_quitting:
            try:
                data = self.socket.recv(1024)
                if not data:
                    logging.warning("No data received, server might have closed connection.")
                    self.disconnect()
                    break

                buffer += data.decode('utf-8')
                while '\n' in buffer:
                    line, buffer = buffer.split('\n', 1)
                    line = line.strip()
                    if line and self.on_data_received:
                        if hasattr(self.on_data_received, '__self__') and \
                           hasattr(self.on_data_received.__self__, 'root'): # Check if method of a Tkinter class
                            # Schedule data processing on the main thread
                            self.on_data_received.__self__.root.after(0, lambda l=line: self.on_data_received(l))
                        else: # Fallback or for non-GUI scenarios
                             self.on_data_received(line)


            except socket.timeout:
                logging.debug("Socket timeout while listening.")
                continue 
            except socket.error as e:
                if self.connected: # Avoid logging error if disconnect was intentional (e.g. during app quit)
                    logging.error(f"Receive error: {e}")
                self.disconnect()
                break
            except Exception as e: 
                logging.error(f"An unexpected error occurred during listening: {e}")
                self.disconnect()
                break
        logging.info("Listening loop ended.")


class PlotManager:
    """Handles all Matplotlib plotting logic with dynamic subplot resizing."""
    def __init__(self, fig):
        self.fig = fig
        self.visibility_config = {'3d': True, '2d': True, 'radar': True}
        self.axes_map = {'3d': None, '2d': None, 'radar': None}

        # Black Hole Configuration
        self.hole_center_x = 0.0
        self.hole_center_y = 0.0
        self.hole_radius = 0.75
        self.hole_position = (self.hole_center_x, self.hole_center_y) # For drawing

        # Initial CyBot position on the circumference of the black hole
        initial_cybot_x = self.hole_center_x + self.hole_radius
        initial_cybot_y = self.hole_center_y
        self.cybot_position = (initial_cybot_x, initial_cybot_y, 0.0) # x, y, z
        self.cybot_orientation = 0.0  # Degrees, 0 along positive X-axis, CCW positive

        self.boundary_enabled = False
        self._reconfigure_subplots()

    def _reconfigure_subplots(self):
        self.fig.clf() 

        for key in self.axes_map: 
            self.axes_map[key] = None

        visible_plot_keys = [key for key, is_visible in self.visibility_config.items() if is_visible]
        num_visible = len(visible_plot_keys)

        if num_visible == 0:
            return

        gs = self.fig.add_gridspec(1, num_visible)
        current_gs_idx = 0
        plot_order = ['3d', '2d', 'radar']
        
        for plot_key in plot_order:
            if self.visibility_config[plot_key]:
                if plot_key == '3d':
                    self.axes_map['3d'] = self.fig.add_subplot(gs[0, current_gs_idx], projection='3d')
                elif plot_key == '2d':
                    self.axes_map['2d'] = self.fig.add_subplot(gs[0, current_gs_idx])
                elif plot_key == 'radar':
                    self.axes_map['radar'] = self.fig.add_subplot(gs[0, current_gs_idx], projection='polar')
                current_gs_idx += 1
    
    def set_cybot_position(self, x, y, z=0.0):
        self.cybot_position = (x, y, z)

    def set_cybot_orientation(self, angle_deg):
        self.cybot_orientation = angle_deg % 360

    def _plot_3d_map(self, scan_data):
        ax = self.axes_map.get('3d')
        if not ax: return
        ax.clear()
        cybot_x, cybot_y, cybot_z = self.cybot_position

        # Floor
        xx, yy = np.meshgrid(
            np.linspace(cybot_x - FLOOR_LIMIT, cybot_x + FLOOR_LIMIT, 2),
            np.linspace(cybot_y - FLOOR_LIMIT, cybot_y + FLOOR_LIMIT, 2)
        )
        zz = np.full(xx.shape, 0) # Floor at z=0
        ax.plot_surface(xx, yy, zz, color='lightgreen', alpha=0.5, zorder=0)
        
        # CyBot
        ax.scatter(cybot_x, cybot_y, cybot_z, color='blue', s=100, label="CyBot", zorder=3)
        # Optional: CyBot orientation vector in 3D
        # orientation_rad = np.deg2rad(self.cybot_orientation)
        # arrow_len = 0.2
        # ax.plot([cybot_x, cybot_x + arrow_len * np.cos(orientation_rad)],
        #         [cybot_y, cybot_y + arrow_len * np.sin(orientation_rad)],
        #         [cybot_z, cybot_z], 'b-', linewidth=2, zorder=3)


        for point in scan_data:
            # Assume point.angle is relative to CyBot's forward direction
            obj_world_angle_deg = self.cybot_orientation + point.angle
            obj_world_angle_rad = np.deg2rad(obj_world_angle_deg)

            # Center of the detected object
            obj_x = cybot_x + point.distance * np.cos(obj_world_angle_rad)
            obj_y = cybot_y + point.distance * np.sin(obj_world_angle_rad)
            obj_z_base = 0 # Objects are on the floor

            dx, dy, dz = point.width, point.width, OBJECT_HEIGHT_3D 
            # Draw bar centered at (obj_x, obj_y)
            ax.bar3d(obj_x - dx / 2, obj_y - dy / 2, obj_z_base, 
                      dx, dy, dz, shade=True, color='white', edgecolor='black', zorder=2)

        ax.set_xlim(cybot_x - CYBOT_VIEW_RANGE, cybot_x + CYBOT_VIEW_RANGE)
        ax.set_ylim(cybot_y - CYBOT_VIEW_RANGE, cybot_y + CYBOT_VIEW_RANGE)
        ax.set_zlim(0, CYBOT_VIEW_RANGE) # Z starts from 0
        ax.set_xlabel('X (m)')
        ax.set_ylabel('Y (m)')
        ax.set_zlabel('Height (m)')
        ax.set_title("CyBot 3D Map")
        ax.view_init(elev=30, azim=120)
        ax.legend(loc='upper left')

    def _plot_2d_map(self, scan_data):
        ax = self.axes_map.get('2d')
        if not ax: return
        ax.clear()
        cybot_x, cybot_y, _ = self.cybot_position
        
        # Plot CyBot
        ax.plot(cybot_x, cybot_y, 'bo', markersize=8, label="CyBot")

        # Plot CyBot orientation arrow
        arrow_len = 0.2 
        orientation_rad = np.deg2rad(self.cybot_orientation)
        arrow_end_x = cybot_x + arrow_len * np.cos(orientation_rad)
        arrow_end_y = cybot_y + arrow_len * np.sin(orientation_rad)
        ax.plot([cybot_x, arrow_end_x], [cybot_y, arrow_end_y], 'b-', linewidth=2)

        for point in scan_data:
            # Assume point.angle is relative to CyBot's forward direction
            obj_world_angle_deg = self.cybot_orientation + point.angle
            obj_world_angle_rad = np.deg2rad(obj_world_angle_deg)

            # Center of the detected object segment
            center_x = cybot_x + point.distance * np.cos(obj_world_angle_rad)
            center_y = cybot_y + point.distance * np.sin(obj_world_angle_rad)

            half_width = point.width / 2
            
            # Line segment perpendicular to the direction from CyBot to object
            perp_angle_rad = obj_world_angle_rad + np.pi / 2 
            x1 = center_x + half_width * np.cos(perp_angle_rad)
            y1 = center_y + half_width * np.sin(perp_angle_rad)
            x2 = center_x - half_width * np.cos(perp_angle_rad)
            y2 = center_y - half_width * np.sin(perp_angle_rad)
            ax.plot([x1, x2], [y1, y2], color='black', linewidth=3)

        ax.set_xlim(cybot_x - CYBOT_VIEW_RANGE, cybot_x + CYBOT_VIEW_RANGE)
        ax.set_ylim(cybot_y - CYBOT_VIEW_RANGE, cybot_y + CYBOT_VIEW_RANGE)
        ax.set_xlabel('X (m)')
        ax.set_ylabel('Y (m)')
        ax.set_title("CyBot 2D Top-Down Map")
        ax.grid(True)
        ax.set_aspect('equal', adjustable='box')
        
        # Draw black hole
        if self.hole_position:
            hole_circle = plt.Circle(self.hole_position, self.hole_radius, 
                                     color='black', alpha=0.8, zorder=1)
            ax.add_patch(hole_circle)

        # Draw boundary if enabled
        if self.boundary_enabled:
            boundary_radius = CYBOT_VIEW_RANGE 
            boundary_circle = plt.Circle((cybot_x, cybot_y), boundary_radius, color='red', 
                                         fill=False, linestyle='--', linewidth=2, zorder=1)
            ax.add_patch(boundary_circle)
        
        ax.legend(loc='upper left')
    
    def _plot_radar_map(self, ir_data):
        ax = self.axes_map.get('radar')
        if not ax: return
        ax.clear()
        if ir_data: 
            angles_rad = [np.deg2rad(p.angle) for p in ir_data]
            # Strengths: original IR sensor might give low for strong, high for weak.
            # This inverts it so high on plot means strong reflection.
            strengths = [(RADAR_MAX_IR_STRENGTH - p.strength) for p in ir_data] 
            ax.plot(angles_rad, strengths, 'm.-', markersize=5, linewidth=1.5) 
        
        # Ylim for inverted strength. If p.strength is 0-4095, then inverted is 4096-1.
        # Original ylim was (2048, RADAR_MAX_IR_STRENGTH), showing only "stronger" half.
        # For full range: ax.set_ylim(0, RADAR_MAX_IR_STRENGTH)
        ax.set_ylim(2048, RADAR_MAX_IR_STRENGTH) # Keeping original behavior
        ax.set_title("Raw IR Strength (0-180 deg)")
        ax.set_yticks(np.linspace(2048, RADAR_MAX_IR_STRENGTH, 4)) 
        ax.set_rlabel_position(45) 
        ax.set_theta_zero_location('E') # East, CyBot's front assumed 0 degrees on this plot
        ax.set_theta_direction(1) # Angles increase counter-clockwise (standard for polar)
        ax.set_thetamin(0)
        ax.set_thetamax(180)
        ax.grid(True)

    def update_plots(self, scan_data, ir_data):
        self._plot_3d_map(scan_data)
        self._plot_2d_map(scan_data)
        self._plot_radar_map(ir_data)

        if any(ax is not None for ax in self.axes_map.values()): 
            try:
                self.fig.tight_layout(pad=1.5) 
            except Exception as e:
                logging.debug(f"tight_layout failed: {e}")
            self.fig.canvas.draw_idle()
        elif not any(self.visibility_config.values()): 
            self.fig.canvas.draw_idle() 

    def save_plots(self, filename="cybot_maps.png"):
        try:
            script_dir = os.path.dirname(__file__) if '__file__' in globals() else os.getcwd()
            save_path = os.path.join(script_dir, filename)
            self.fig.savefig(save_path, bbox_inches='tight')
            logging.info(f"Saved maps to {save_path}")
        except Exception as e:
            logging.error(f"Error saving image: {e}")

    def toggle_plot_visibility(self, plot_key):
        if plot_key in self.visibility_config:
            self.visibility_config[plot_key] = not self.visibility_config[plot_key]
            self._reconfigure_subplots()
            logging.info(f"{plot_key.upper()} Map visibility toggled to: {self.visibility_config[plot_key]}")
        else:
            logging.warning(f"Attempted to toggle unknown plot key: {plot_key}")

    def set_hole(self, x, y, radius): # Though hole is fixed for now
        self.hole_position = (x, y)
        self.hole_radius = radius

    def enable_boundary(self, enabled=True):
        self.boundary_enabled = enabled
            

class CyBotApp:
    def __init__(self, root):
        self.root = root
        self.root.title("CyBot Mapping GUI (IR Radar) - Dynamic Layout & Control")
        self._quitting = False 

        self.scan_data_points = []
        self.ir_data_points = []

        self.network_client = NetworkClient(HOST_IP, HOST_PORT, SOCKET_TIMEOUT)
        self.network_client.on_connection_status_change = self._handle_connection_status_change
        self.network_client.on_data_received = self._process_data_line
        # Pass the quitting state/setter to the client
        self.network_client.app_quitting = self._quitting


        self._setup_gui()
        self.plot_manager = PlotManager(self.fig)
        
        self.plot_manager.update_plots(self.scan_data_points, self.ir_data_points) 

        self._bind_movement_keys()

        threading.Thread(target=self.network_client.connect, daemon=True).start()

    def _setup_gui(self):
        top_frame = ttk.Frame(self.root)
        top_frame.grid(row=0, column=0, sticky="ew", padx=10, pady=5)

        plot_frame = ttk.Frame(self.root)
        plot_frame.grid(row=1, column=0, sticky="nsew", padx=10, pady=5)
        
        bottom_frame = ttk.Frame(self.root)
        bottom_frame.grid(row=2, column=0, sticky="ew", padx=10, pady=5)

        self.root.grid_rowconfigure(1, weight=1)
        self.root.grid_columnconfigure(0, weight=1)

        controls_frame = ttk.LabelFrame(top_frame, text="Controls", padding=10)
        controls_frame.pack(side=tk.LEFT, fill=tk.X, expand=True, padx=(0,5))

        self.conn_status_label = ttk.Label(controls_frame, text="Disconnected", foreground="red", font=("Arial", 10, "bold"))
        self.conn_status_label.grid(row=0, column=0, sticky="w", padx=5, pady=2)
        self.scan_button = ttk.Button(controls_frame, text="Start Scan", command=self._start_scan_action, state="disabled")
        self.scan_button.grid(row=0, column=1, padx=5, pady=2)
        self.save_map_button = ttk.Button(controls_frame, text="Save Map", command=self._save_map_action, state="disabled")
        self.save_map_button.grid(row=0, column=2, padx=5, pady=2)
        self.quit_button = ttk.Button(controls_frame, text="Quit", command=self._quit_app)
        self.quit_button.grid(row=0, column=3, padx=5, pady=2)

        visibility_frame = ttk.LabelFrame(top_frame, text="Plot Visibility", padding=10)
        visibility_frame.pack(side=tk.LEFT, fill=tk.X, padx=(5,0))

        self.toggle_3d_button = ttk.Button(visibility_frame, text="Toggle 3D Map",
                                          command=lambda: self._toggle_plot_and_update('3d'))
        self.toggle_3d_button.grid(row=0, column=0, padx=5, pady=2)
        self.toggle_2d_button = ttk.Button(visibility_frame, text="Toggle 2D Map",
                                          command=lambda: self._toggle_plot_and_update('2d'))
        self.toggle_2d_button.grid(row=0, column=1, padx=5, pady=2)
        self.toggle_radar_button = ttk.Button(visibility_frame, text="Toggle IR Radar",
                                             command=lambda: self._toggle_plot_and_update('radar'))
        self.toggle_radar_button.grid(row=0, column=2, padx=5, pady=2)

        self.fig = plt.figure(figsize=(12, 7))
        self.canvas = FigureCanvasTkAgg(self.fig, master=plot_frame)
        self.canvas_widget = self.canvas.get_tk_widget()
        self.canvas_widget.pack(fill=tk.BOTH, expand=True)

        cmd_frame = ttk.LabelFrame(bottom_frame, text="Manual Command Input", padding=10)
        cmd_frame.pack(fill=tk.X, expand=True)
        self.cmd_entry = ttk.Entry(cmd_frame, width=40)
        self.cmd_entry.grid(row=0, column=0, padx=5, pady=5, sticky="ew")
        self.cmd_entry.bind("<Return>", self._send_manual_command_event)
        cmd_send_button = ttk.Button(cmd_frame, text="Send", command=self._send_manual_command_action)
        cmd_send_button.grid(row=0, column=1, padx=5, pady=5)
        cmd_clear_button = ttk.Button(cmd_frame, text="Clear", command=lambda: self.cmd_entry.delete(0, tk.END))
        cmd_clear_button.grid(row=0, column=2, padx=5, pady=5)
        cmd_frame.grid_columnconfigure(0, weight=1)

        self.root.focus_set() # Ensure root window can get key events

    def _bind_movement_keys(self):
        self.root.bind('w', self._move_forward_action)
        self.root.bind('s', self._move_backward_action)
        self.root.bind('a', self._turn_left_action)
        self.root.bind('d', self._turn_right_action)
        # For key release if continuous movement was desired (not implemented here)
        # self.root.bind('<KeyRelease-w>', self._stop_action_placeholder) 

    def _move_forward_action(self, event=None):
        if not self.network_client.connected or not self.plot_manager: return
        distance_m = 0.04  # 4 cm
        current_x, current_y, current_z = self.plot_manager.cybot_position
        current_orientation_deg = self.plot_manager.cybot_orientation
        orientation_rad = np.deg2rad(current_orientation_deg)

        new_x = current_x + distance_m * np.cos(orientation_rad)
        new_y = current_y + distance_m * np.sin(orientation_rad)

        self.plot_manager.set_cybot_position(new_x, new_y, current_z)
        if self.network_client.send_command(CMD_MOVE_FORWARD):
            logging.info(f"CMD_MOVE_FORWARD sent. New pos: ({new_x:.2f}, {new_y:.2f})")
        else: logging.error("Failed to send CMD_MOVE_FORWARD.")
        self.plot_manager.update_plots(self.scan_data_points, self.ir_data_points)

    def _move_backward_action(self, event=None):
        if not self.network_client.connected or not self.plot_manager: return
        distance_m = 0.04  # 4 cm
        current_x, current_y, current_z = self.plot_manager.cybot_position
        current_orientation_deg = self.plot_manager.cybot_orientation
        orientation_rad = np.deg2rad(current_orientation_deg)

        new_x = current_x - distance_m * np.cos(orientation_rad)
        new_y = current_y - distance_m * np.sin(orientation_rad)

        self.plot_manager.set_cybot_position(new_x, new_y, current_z)
        if self.network_client.send_command(CMD_MOVE_BACKWARD):
            logging.info(f"CMD_MOVE_BACKWARD sent. New pos: ({new_x:.2f}, {new_y:.2f})")
        else: logging.error("Failed to send CMD_MOVE_BACKWARD.")
        self.plot_manager.update_plots(self.scan_data_points, self.ir_data_points)

    def _turn_left_action(self, event=None):
        if not self.network_client.connected or not self.plot_manager: return
        angle_delta_deg = 10
        new_orientation_deg = (self.plot_manager.cybot_orientation + angle_delta_deg)
        self.plot_manager.set_cybot_orientation(new_orientation_deg)
        
        if self.network_client.send_command(CMD_TURN_LEFT):
            logging.info(f"CMD_TURN_LEFT sent. New orientation: {self.plot_manager.cybot_orientation:.1f} deg")
        else: logging.error("Failed to send CMD_TURN_LEFT.")
        self.plot_manager.update_plots(self.scan_data_points, self.ir_data_points)

    def _turn_right_action(self, event=None):
        if not self.network_client.connected or not self.plot_manager: return
        angle_delta_deg = 10
        new_orientation_deg = (self.plot_manager.cybot_orientation - angle_delta_deg)
        self.plot_manager.set_cybot_orientation(new_orientation_deg)

        if self.network_client.send_command(CMD_TURN_RIGHT):
            logging.info(f"CMD_TURN_RIGHT sent. New orientation: {self.plot_manager.cybot_orientation:.1f} deg")
        else: logging.error("Failed to send CMD_TURN_RIGHT.")
        self.plot_manager.update_plots(self.scan_data_points, self.ir_data_points)

    def _toggle_plot_and_update(self, plot_key):
        if self.plot_manager:
            self.plot_manager.toggle_plot_visibility(plot_key)
            self.plot_manager.update_plots(self.scan_data_points, self.ir_data_points)

    def _handle_connection_status_change(self, connected):
        self.root.after(0, self._update_gui_for_connection_status, connected)

    def _update_gui_for_connection_status(self, connected):
        if self._quitting: return 

        if connected:
            self.conn_status_label.config(text="Connected", foreground="green")
            self.scan_button.config(state="normal")
            if not hasattr(self, '_listening_thread') or not self._listening_thread.is_alive():
                self._listening_thread = threading.Thread(target=self.network_client.start_listening, daemon=True)
                self._listening_thread.start()
        else:
            self.conn_status_label.config(text="Disconnected", foreground="red")
            self.scan_button.config(state="disabled")
            self.save_map_button.config(state="disabled") 
            if not self._quitting and not self.network_client.app_quitting : 
                logging.info("Connection lost. Attempting to reconnect...")
                # Check if a reconnect thread is already running for this client
                # This simple version just starts a new attempt.
                threading.Thread(target=self.network_client.connect, daemon=True).start()

    def _process_data_line(self, line): 
        if self._quitting: return
        try:
            if line == MSG_END_OF_SCAN:
                logging.info("End of scan data received.")
                self.plot_manager.update_plots(self.scan_data_points, self.ir_data_points)
                self.save_map_button.config(state="normal" if self.scan_data_points or self.ir_data_points else "disabled")
            elif line.startswith(MSG_PREFIX_ANGLE):
                parts = line.split()
                if len(parts) == 6: # ANGLE <val> DIST_MM <val> WIDTH_CM <val>
                    angle, dist_cm, width_m = float(parts[1]), float(parts[3])/10.0, float(parts[5])/100.0
                    self.scan_data_points.append(ScanPoint(angle, dist_cm / 100.0, width_m)) # Store dist in meters
                else: logging.warning(f"Malformed ANGLE data: {line}")
            elif line.startswith(MSG_PREFIX_IR_RAW):
                parts = line.split()
                if len(parts) == 3:
                    angle, strength = float(parts[1]), float(parts[2])
                    self.ir_data_points.append(IRPoint(angle, strength))
                else: logging.warning(f"Malformed {MSG_PREFIX_IR_RAW} data: {line}")
            else:
                if line: logging.info(f"CyBot Msg: {line}")
        except ValueError as e:
            logging.error(f"Error parsing data line '{line}': {e}")
        except Exception as e:
            logging.error(f"Unexpected error processing line '{line}': {e}")

    def _start_scan_action(self):
        self.scan_data_points.clear()
        self.ir_data_points.clear()
        if hasattr(self, 'plot_manager') and self.plot_manager:
            self.plot_manager.update_plots(self.scan_data_points, self.ir_data_points)
        self.save_map_button.config(state="disabled")
        if self.network_client.send_command(CMD_SCAN):
            logging.info("Scan command sent.")
        else:
            logging.error("Failed to send scan command.")

    def _send_manual_command_action(self):
        cmd = self.cmd_entry.get().strip()
        if cmd:
            if self.network_client.send_command(cmd + "\n"):
                logging.info(f"Manual command '{cmd}' sent.")
            else:
                logging.error(f"Failed to send manual command '{cmd}'.")
    
    def _send_manual_command_event(self, event):
        self._send_manual_command_action()

    def _save_map_action(self):
        if self.plot_manager and (self.scan_data_points or self.ir_data_points):
            self.plot_manager.save_plots()
        else:
            logging.info("No scan data to save or plot manager not ready.")

    def _quit_app(self):
        if self._quitting: return 
        logging.info("Quit action initiated.")
        self._quitting = True
        self.network_client.app_quitting = True # Inform network client

        if self.network_client.connected:
            self.network_client.send_command(CMD_QUIT) 
            self.root.after(100, self._finalize_quit_step1)
        else:
            self._finalize_quit_step1()
            
    def _finalize_quit_step1(self):
        self.network_client.disconnect() 
        self.root.after(50, self._finalize_quit_step2) 

    def _finalize_quit_step2(self):
        self.root.quit()
        self.root.destroy()
        logging.info("Application closed.")

if __name__ == "__main__":
    root = tk.Tk()
    app = CyBotApp(root)
    root.protocol("WM_DELETE_WINDOW", app._quit_app)
    root.mainloop()