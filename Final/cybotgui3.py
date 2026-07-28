import socket
import threading
import tkinter as tk
from tkinter import ttk
import time
import os
import math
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

MSG_END_OF_SCAN = "END"
MSG_PREFIX_ANGLE = "ANGLE"
MSG_PREFIX_IR_RAW = "IR_RAW"
MSG_PREFIX_POSE = "POSE"
MSG_SPAWN_HOLE = "HOLE"
MSG_SPAWN_BOUND = "BOUND"
MSG_SPAWN_BUMP = "BUMP"

FLOOR_LIMIT = 1.0
CYBOT_VIEW_RANGE = 1.0
OBJECT_HEIGHT_3D = 0.12
RADAR_MAX_IR_STRENGTH = 4096

HOLE_SIZE_M = 0.4
BOUND_SIZE_M = 0.1
BUMP_SIZE_M = 0.1

logging.basicConfig(level=logging.INFO, format='%(asctime)s - %(levelname)s - %(message)s')


@dataclass
class ScanPoint:
    angle: float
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

    def connect(self):
        while not self.connected and not (hasattr(self, '_app_quitting') and self._app_quitting): # Prevent reconnect if app is quitting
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
                # Check again before sleeping if app is quitting
                if hasattr(self, '_app_quitting') and self._app_quitting:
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
        while self.connected and self.socket:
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
                        # Schedule data processing on the main thread
                        if hasattr(self.on_data_received, 'im_self') and \
                           hasattr(self.on_data_received.im_self, 'root'):
                           self.on_data_received.im_self.root.after(0, lambda l=line: self.on_data_received(l))
                        else: # Fallback or for non-GUI scenarios
                            self.on_data_received(line)


            except socket.timeout:
                logging.debug("Socket timeout while listening.")
                continue # Normal for non-blocking with timeout
            except socket.error as e:
                logging.error(f"Receive error: {e}")
                self.disconnect()
                break
            except Exception as e: # Catch other potential errors
                logging.error(f"An unexpected error occurred during listening: {e}")
                self.disconnect()
                break
        logging.info("Listening loop ended.")


class PlotManager:
    """Handles all Matplotlib plotting logic with dynamic subplot resizing."""
    def __init__(self, fig):
        self.fig = fig
        self.visibility_config = {'3d': True, '2d': True, 'radar': True}
        self.axes_map = {'3d': None, '2d': None, 'radar': None} # Holds Axes objects
        self.cybot_position = (0, 0, 0)
        self.cybot_heading = 0
        self.cybot_plot_2d = None
        self.hole_plot_2d = None
        self.hole_circle = None
        self.bound_plot_2d = None
        self.bound_line = None
        self.cybot_orientation_arrow_artist = None
        self._reconfigure_subplots() # Initial setup

    def _reconfigure_subplots(self):
        self.fig.clf() # Clear the entire figure

        for key in self.axes_map: # Ensure old references are cleared
            self.axes_map[key] = None

        visible_plot_keys = [key for key, is_visible in self.visibility_config.items() if is_visible]
        num_visible = len(visible_plot_keys)

        if num_visible == 0:
            # No plots to show, figure remains clear
            return

        gs = self.fig.add_gridspec(1, num_visible)
        current_gs_idx = 0

        # Order matters for display if you have a preference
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
        
        # Apply tight_layout after configuring subplots
        # We'll call this in update_plots after data is drawn
        # self.fig.tight_layout()

    def set_cybot_position(self, x, y):
        z = 0
        self.cybot_position = (x, y, z)

    def set_cybot_heading(self, angle):
        self.cybot_heading = angle

    def _plot_3d_map(self, scan_data):
        ax = self.axes_map.get('3d')
        if not ax: return
        ax.clear()
        cybot_x, cybot_y, cybot_z = self.cybot_position

        xx, yy = np.meshgrid(
            np.linspace(cybot_x - FLOOR_LIMIT, cybot_x + FLOOR_LIMIT, 2),
            np.linspace(cybot_y - FLOOR_LIMIT, cybot_y + FLOOR_LIMIT, 2)
        )
        zz = np.full(xx.shape, 0)
        ax.plot_surface(xx, yy, zz, color='lightgreen', alpha=0.5, zorder=0)
        ax.scatter(cybot_x, cybot_y, cybot_z, color='blue', s=100, label="CyBot", zorder=3)

        for point in scan_data:
            theta_rad = np.deg2rad(point.angle)
            obj_x = point.distance * np.cos(theta_rad) + cybot_x
            obj_y = point.distance * np.sin(theta_rad) + cybot_y
            obj_z = 0
            dx, dy, dz = point.width, point.width, OBJECT_HEIGHT_3D
            ax.bar3d(obj_x - dx / 2, obj_y - dy / 2, obj_z, dx, dy, dz, shade=True, color='white', edgecolor='black', zorder=2)

        ax.set_xlim(cybot_x - CYBOT_VIEW_RANGE, cybot_x + CYBOT_VIEW_RANGE)
        ax.set_ylim(cybot_y - CYBOT_VIEW_RANGE, cybot_y + CYBOT_VIEW_RANGE)
        ax.set_zlim(0, CYBOT_VIEW_RANGE)
        ax.set_xlabel('X (m)')
        ax.set_ylabel('Y (m)')
        ax.set_zlabel('Height (m)')
        ax.set_title("CyBot 3D Map")
        ax.view_init(elev=30, azim=120)
        if scan_data or self.cybot_position != (0,0,0):
             ax.legend(loc='upper left')

    def _plot_2d_cybot(self):
        ax = self.axes_map.get('2d')
        if not ax:
            print("2D axes or CyBot plot not initialized. Cannot update position only.")
            return
        # Update the data for the existing CyBot plot object
        cybot_x, cybot_y, _ = self.cybot_position
        self.cybot_plot_2d, = ax.plot(cybot_x, cybot_y, 'bo', markersize=10, label="CyBot")

        arrow_len = 0.21 * 0.5
        orientation_rad = np.deg2rad(self.cybot_heading)
        arrow_end_x = cybot_x + arrow_len * np.sin(orientation_rad)
        arrow_end_y = cybot_y + arrow_len * np.cos(orientation_rad)
        if self.cybot_orientation_arrow_artist:
    
            for line_artist in self.cybot_orientation_arrow_artist:
                if line_artist.axes: # Check if it's still on a plot
                    line_artist.remove()
            self.cybot_orientation_arrow_artist = None # Clear the old reference
        self.cybot_orientation_arrow_artist = ax.plot([cybot_x, arrow_end_x], [cybot_y, arrow_end_y], 'black', linewidth=1.5, zorder=5)

        # Update plot limits to keep CyBot visible
        ax.set_xlim(cybot_x - CYBOT_VIEW_RANGE, cybot_x + CYBOT_VIEW_RANGE)
        ax.set_ylim(cybot_y - CYBOT_VIEW_RANGE, cybot_y + CYBOT_VIEW_RANGE)

        # Redraw the canvas to show only the updated point
        if any(ax is not None for ax in self.axes_map.values()): # If any plot is visible
            try:
                # Apply tight_layout only if there are axes.
                # This can sometimes fail if the figure is too small or plots are complex.
                self.fig.tight_layout(pad=1.5) # Add some padding
            except Exception as e:
                logging.debug(f"tight_layout failed: {e}")
            self.fig.canvas.draw_idle()
        elif not any(self.visibility_config.values()): # All plots are meant to be hidden
             # _reconfigure_subplots already did fig.clf() if num_visible is 0
             self.fig.canvas.draw_idle() # Ensure canvas is updated to blank state

    def _plot_2d_hole(self, x, y):
        ax = self.axes_map.get('2d')
        if not ax:
            print("ax not initialized, hole cannot be added")
            return
        self.hole_plot_2d = x, y
        self.hole_circle = plt.Circle(self.hole_plot_2d, 0.3, color = 'black', alpha = 0.5, zorder = 1, label = "hole")
        ax.add_patch(self.hole_circle)

        if any(ax is not None for ax in self.axes_map.values()): # If any plot is visible
            try:
                # Apply tight_layout only if there are axes.
                # This can sometimes fail if the figure is too small or plots are complex.
                self.fig.tight_layout(pad=1.5) # Add some padding
            except Exception as e:
                logging.debug(f"tight_layout failed: {e}")
            self.fig.canvas.draw_idle()
        elif not any(self.visibility_config.values()): # All plots are meant to be hidden
             # _reconfigure_subplots already did fig.clf() if num_visible is 0
             self.fig.canvas.draw_idle() # Ensure canvas is updated to blank state
    
    def _plot_2d_bump(self, x, y):
        ax = self.axes_map.get('2d')
        if not ax:
            print("ax not initialized, hole cannot be added")
            return
        self.bump_plot_2d = x, y
        self.bump_circle = plt.Circle(self.bump_plot_2d, 0.05, color = 'red', alpha = 0.5, zorder = 1, label = "Bump")
        ax.add_patch(self.bump_circle)

        if any(ax is not None for ax in self.axes_map.values()): # If any plot is visible
            try:
                # Apply tight_layout only if there are axes.
                # This can sometimes fail if the figure is too small or plots are complex.
                self.fig.tight_layout(pad=1.5) # Add some padding
            except Exception as e:
                logging.debug(f"tight_layout failed: {e}")
            self.fig.canvas.draw_idle()
        elif not any(self.visibility_config.values()): # All plots are meant to be hidden
             # _reconfigure_subplots already did fig.clf() if num_visible is 0
             self.fig.canvas.draw_idle() # Ensure canvas is updated to blank state

    def _plot_2d_bound(self, x, y):
        ax = self.axes_map.get('2d')
        if not ax:
            print("ax not initialized, bound cannot be added")
            return

        self.bound_plot_2d = x, y
        BOUND_SIZE_M = 1.0  # Assuming BOUND_SIZE_M is defined elsewhere, using a placeholder value
        half_length = BOUND_SIZE_M / 2.0

        # Convert heading to radians
        heading_radians = math.radians(self.cybot_heading)

        # Calculate the angle perpendicular to the heading (add 90 degrees or pi/2 radians)
        perpendicular_radians = heading_radians + math.pi / 2

        # Calculate the start and end points of the perpendicular line segment
        x_start = x - half_length * math.sin(perpendicular_radians)
        y_start = y - half_length * math.cos(perpendicular_radians)
        x_end = x + half_length * math.sin(perpendicular_radians)
        y_end = y + half_length * math.cos(perpendicular_radians)

        # If bound_line already exists, update its data
        if self.bound_line:
            self.bound_line.set_data([x_start, x_end], [y_start, y_end])
        else:
            # Otherwise, create a new line plot
            self.bound_line = ax.plot([x_start, x_end], [y_start, y_end], color='red', linewidth=1, linestyle='-', zorder=0, label="bound")[0]

        if any(ax is not None for ax in self.axes_map.values()): # If any plot is visible
            try:
                # Apply tight_layout only if there are axes.
                # This can sometimes fail if the figure is too small or plots are complex.
                self.fig.tight_layout(pad=1.5) # Add some padding
            except Exception as e:
                logging.debug(f"tight_layout failed: {e}")
            self.fig.canvas.draw_idle()
        elif not any(self.visibility_config.values()): # All plots are meant to be hidden
             # _reconfigure_subplots already did fig.clf() if num_visible is 0
             self.fig.canvas.draw_idle() # Ensure canvas is updated to blank state
         

    def _plot_2d_map(self, scan_data):
        ax = self.axes_map.get('2d')
        if not ax: return
        ax.clear()
        
        cybot_x, cybot_y, _ = self.cybot_position
        self.cybot_plot_2d, = ax.plot(cybot_x, cybot_y, 'bo', markersize=10, label="CyBot")

        for point in scan_data:
            theta_rad = np.deg2rad(point.angle-self.cybot_heading)
            center_x = point.distance * np.cos(theta_rad) + cybot_x
            center_y = point.distance * np.sin(theta_rad) + cybot_y
            half_width = point.width / 2
            x1 = center_x + half_width * np.sin(theta_rad)
            y1 = center_y - half_width * np.cos(theta_rad)
            x2 = center_x - half_width * np.sin(theta_rad)
            y2 = center_y + half_width * np.cos(theta_rad)
            ax.plot([x1, x2], [y1, y2], color='black', linewidth=3)

        ax.set_xlim(cybot_x - CYBOT_VIEW_RANGE, cybot_x + CYBOT_VIEW_RANGE)
        ax.set_ylim(cybot_y - CYBOT_VIEW_RANGE, cybot_y + CYBOT_VIEW_RANGE)
        ax.set_xlabel('X (m)')
        ax.set_ylabel('Y (m)')
        ax.set_title("CyBot 2D Top-Down Map")
        ax.grid(True)
        ax.set_aspect('equal', adjustable='box')
        if scan_data or self.cybot_position != (0,0,0):
            ax.legend(loc='upper left')

    def _plot_radar_map(self, ir_data):
        ax = self.axes_map.get('radar')
        if not ax: return
        ax.clear()
        if ir_data: # Check if there's IR data to plot
            angles_rad = [np.deg2rad(p.angle) for p in ir_data]
            strengths = [(4096 - p.strength) for p in ir_data]
            ax.plot(angles_rad, strengths, 'm.-', markersize=5, linewidth=1.5) # Magenta dots for IR
        ax.set_ylim(2048, RADAR_MAX_IR_STRENGTH)
        ax.set_title("Raw IR Strength (0-180 deg)")
        ax.set_yticks(np.linspace(2048, RADAR_MAX_IR_STRENGTH, 4)) # Dynamic ticks based on max strength
        ax.set_rlabel_position(45) # Move radial labels to avoid overlap
        ax.set_theta_zero_location('E')
        ax.set_theta_direction(1)
        ax.set_thetamin(0)
        ax.set_thetamax(180)
        ax.grid(True)

    def update_plots(self, scan_data, ir_data):
        self._plot_3d_map(scan_data)
        self._plot_2d_map(scan_data)
        self._plot_radar_map(ir_data)

        if any(ax is not None for ax in self.axes_map.values()): # If any plot is visible
            try:
                # Apply tight_layout only if there are axes.
                # This can sometimes fail if the figure is too small or plots are complex.
                self.fig.tight_layout(pad=1.5) # Add some padding
            except Exception as e:
                logging.debug(f"tight_layout failed: {e}")
            self.fig.canvas.draw_idle()
        elif not any(self.visibility_config.values()): # All plots are meant to be hidden
             # _reconfigure_subplots already did fig.clf() if num_visible is 0
             self.fig.canvas.draw_idle() # Ensure canvas is updated to blank state

    def save_plots(self, filename="cybot_maps.png"):
        # Ensure all plots that are configured to be visible are actually drawn for saving
        # This happens naturally if update_plots was called after the last toggle.
        # If you want to save ALL plots regardless of current visibility,
        # you'd need to temporarily set all visibility_config to True, reconfigure, update, save, then revert.
        # For now, it saves the current visual state.
        try:
            script_dir = os.path.dirname(__file__) if '__file__' in globals() else os.getcwd()
            save_path = os.path.join(script_dir, filename)
            self.fig.savefig(save_path, bbox_inches='tight') # Use bbox_inches for better saving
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

class CyBotApp:
    def __init__(self, root):
        self.root = root
        self.root.title("CyBot Mapping GUI (IR Radar) - Dynamic Layout")
        self._quitting = False # Initialize quitting flag

        self.scan_data_points = []
        self.ir_data_points = []
        self.hole_data_points = []
        self.bump_data_points = []
        self.bound_data_points = []

        self.x_value_label = None
        self.x_entry = 0
        self.y_value_label = None
        self.y_entry = 0
        self.heading_value_label = None
        self.heading_entry = 0

        self.network_client = NetworkClient(HOST_IP, HOST_PORT, SOCKET_TIMEOUT)
        self.network_client.on_connection_status_change = self._handle_connection_status_change
        # Pass self._process_data_line directly, it will use root.after internally
        self.network_client.on_data_received = self._process_data_line
        self.network_client._app_quitting = self._quitting # Pass a way for client to know if app is quitting


        self._setup_gui()
        self.plot_manager = PlotManager(self.fig)
        
        self.plot_manager.update_plots(self.scan_data_points, self.ir_data_points) # Initial draw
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
        self.toggle_radar_button = ttk.Button(visibility_frame, text="Clear Plots",
                                              command=lambda: self._clear_plot_action())
        self.toggle_radar_button.grid(row=0, column=3, padx=5, pady=2)

        self.fig = plt.figure(figsize=(12, 7))
        # No plt.subplots_adjust here; GridSpec and tight_layout will manage it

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

        #Pose Data
        position_frame = ttk.LabelFrame(top_frame, text="Position and Heading", padding=10)
        position_frame.pack(side=tk.LEFT, fill=tk.X, padx=(5, 0))

        self.x_value_label = ttk.Label(position_frame, text="X:")
        self.x_value_label.grid(row=0, column=0, sticky="w", padx=5, pady=2)
        self.x_entry = ttk.Entry(position_frame, width=10, state='readonly')
        self.x_entry.grid(row=0, column=1, padx=5, pady=2)

        self.y_value_label = ttk.Label(position_frame, text="Y:")
        self.y_value_label.grid(row=0, column=2, sticky="w", padx=5, pady=2)
        self.y_entry = ttk.Entry(position_frame, width=10, state='readonly')
        self.y_entry.grid(row=0, column=3, padx=5, pady=2)

        self.heading_value_label = ttk.Label(position_frame, text="Heading:")
        self.heading_value_label.grid(row=0, column=4, sticky="w", padx=5, pady=2)
        self.heading_entry = ttk.Entry(position_frame, width=10, state='readonly')
        self.heading_entry.grid(row=0, column=5, padx=5, pady=2)

        # IR Left display
        self.ir_left_label = ttk.Label(position_frame, text="IRLeft:")
        self.ir_left_label.grid(row=1, column=0, sticky="w", padx=5, pady=2)
        self.ir_left_entry = ttk.Entry(position_frame, width=10, state='readonly')
        self.ir_left_entry.grid(row=1, column=1, padx=5, pady=2)

        # IR Omni
        self.ir_omni_label = ttk.Label(position_frame, text="IROmni:")
        self.ir_omni_label.grid(row=1, column=2, sticky="w", padx=5, pady=2)
        self.ir_omni_entry = ttk.Entry(position_frame, width=10, state='readonly')
        self.ir_omni_entry.grid(row=1, column=3, padx=5, pady=2)

        #IR Right
        self.ir_right_label = ttk.Label(position_frame, text="IRRight:")
        self.ir_right_label.grid(row=1, column=4, sticky="w", padx=5, pady=2)
        self.ir_right_entry = ttk.Entry(position_frame, width=10, state='readonly')
        self.ir_right_entry.grid(row=1, column=5, padx=5, pady=2)


    def _bind_movement_keys(self):
        self.root.bind('w', self._move_forward_action)
        self.root.bind('s', self._move_backward_action)
        self.root.bind('a', self._turn_left_action)
        self.root.bind('d', self._turn_right_action)
        self.root.bind('l', self._IR_dock_action)

    def _IR_dock_action(self, event = None):
        if not self.network_client.connected or not self.plot_manager: return

        if self.network_client.send_command("l\n"):
            logging.info(f"IR Dock Action sent.")
        else: logging.error("Failed to send IR Dock Action.")

    def _move_forward_action(self, event=None):
        if not self.network_client.connected or not self.plot_manager: return

        if self.network_client.send_command("w\n"):
            logging.info(f"CMD_MOVE_FORWARD sent.")
        else: logging.error("Failed to send CMD_MOVE_FORWARD.")

    def _move_backward_action(self, event=None):
        if not self.network_client.connected or not self.plot_manager: return

        if self.network_client.send_command("s\n"):
            logging.info(f"CMD_MOVE_BACKWARD sent.")
        else: logging.error("Failed to send CMD_MOVE_BACKWARD.")

    def _turn_left_action(self, event=None):
        if not self.network_client.connected or not self.plot_manager: return
        
        if self.network_client.send_command("a\n"):
            logging.info(f"CMD_TURN_LEFT sent.")
        else: logging.error("Failed to send CMD_TURN_LEFT.")

    def _turn_right_action(self, event=None):
        if not self.network_client.connected or not self.plot_manager: return

        if self.network_client.send_command("d\n"):
            logging.info(f"CMD_TURN_RIGHT sent.")
        else: logging.error("Failed to send CMD_TURN_RIGHT.")

    def update_position_heading(self, x, y, heading):
        # Temporarily change state to normal to insert text
        self.x_entry.config(state='normal')
        self.y_entry.config(state='normal')
        self.heading_entry.config(state='normal')

        # Clear previous values
        self.x_entry.delete(0, tk.END)
        self.y_entry.delete(0, tk.END)
        self.heading_entry.delete(0, tk.END)

        # Insert new values
        self.x_entry.insert(0, str(x))
        self.y_entry.insert(0, str(y))
        self.heading_entry.insert(0, str(heading))

        # Change state back to readonly
        self.x_entry.config(state='readonly')
        self.y_entry.config(state='readonly')
        self.heading_entry.config(state='readonly')
    
    def update_docking_data(self, left, right, omni):
        # Temporarily change state to normal to insert text
        self.ir_left_entry.config(state='normal')
        self.ir_right_entry.config(state='normal')
        self.ir_omni_entry.config(state='normal')

        # Clear previous values
        self.ir_left_entry.delete(0, tk.END)
        self.ir_right_entry.delete(0, tk.END)
        self.ir_omni_entry.delete(0, tk.END)

        # Insert new values
        self.ir_left_entry.insert(0, str(left))
        self.ir_right_entry.insert(0, str(right))
        self.ir_omni_entry.insert(0, str(omni))

        # Change state back to readonly
        self.ir_left_entry.config(state='readonly')
        self.ir_right_entry.config(state='readonly')
        self.ir_omni_entry.config(state='readonly')

    def _toggle_plot_and_update(self, plot_key):
        if self.plot_manager:
            self.plot_manager.toggle_plot_visibility(plot_key)
            # After reconfiguring, update plots with current data
            self.plot_manager.update_plots(self.scan_data_points, self.ir_data_points)

    def _handle_connection_status_change(self, connected):
        # Ensure GUI updates are on the main thread
        self.root.after(0, self._update_gui_for_connection_status, connected)

    def _update_gui_for_connection_status(self, connected):
        if self._quitting: return # Don't update GUI if quitting

        if connected:
            self.conn_status_label.config(text="Connected", foreground="green")
            self.scan_button.config(state="normal")
            if not hasattr(self, '_listening_thread') or not self._listening_thread.is_alive():
                self._listening_thread = threading.Thread(target=self.network_client.start_listening, daemon=True)
                self._listening_thread.start()
        else:
            self.conn_status_label.config(text="Disconnected", foreground="red")
            self.scan_button.config(state="disabled")
            self.save_map_button.config(state="disabled") # Also disable save if disconnected
            if not self._quitting: # Check if not already in quitting process
                 logging.info("Connection lost. Attempting to reconnect...")
                 # Start reconnect in a new thread to not block GUI
                 threading.Thread(target=self.network_client.connect, daemon=True).start()

    def _process_data_line(self, line): # This is now called by root.after, so it's on main thread
        if self._quitting: return
        try:
            # logging.debug(f"GUI Processing line: {line}") # Can be too verbose
            if line == MSG_END_OF_SCAN:
                logging.info("End of scan data received.")
                self.plot_manager.update_plots(self.scan_data_points, self.ir_data_points)
                if self.scan_data_points or self.ir_data_points:
                    self.save_map_button.config(state="normal")
                else:
                    self.save_map_button.config(state="disabled")
            elif line == "MOVE":
                self.plot_manager._plot_2d_cybot()

            elif line.startswith(MSG_PREFIX_ANGLE):
                parts = line.split()
                if len(parts) == 6:
                    angle, dist, width = float(parts[1]), float(parts[3])/10.0, float(parts[5])/100.0
                    self.scan_data_points.append(ScanPoint(angle, dist, width))
                else: logging.warning(f"Malformed ANGLE data: {line}")

            elif line.startswith("IRDOCK"):
                parts = line.split()
                if len(parts) == 4:
                    left, omni, right = float(parts[1]), float(parts[2]), float(parts[3])
                    self.update_docking_data(left, right, omni)
                else: logging.warning(f"Malformed IRDOCK data: {line}")

            elif line.startswith(MSG_PREFIX_IR_RAW):
                parts = line.split()
                if len(parts) == 3:
                    angle, strength = float(parts[1]), float(parts[2])
                    self.ir_data_points.append(IRPoint(angle, strength))
                else: logging.warning(f"Malformed {MSG_PREFIX_IR_RAW} data: {line}")

            elif line.startswith(MSG_PREFIX_POSE):
                parts = line.split()
                if len(parts) == 4:
                    xr, yr, hr = float(parts[1]), float(parts[2]), float(parts[3])
                    self.update_position_heading(yr/1000, xr/1000, hr)
                    self.plot_manager.set_cybot_position(yr/1000, xr/1000)
                    self.plot_manager.set_cybot_heading(hr)
                else: logging.warning(f"Malformed pose data: {line}")
            
            elif line.startswith(MSG_SPAWN_HOLE):
                logging.info(f"'{MSG_SPAWN_HOLE}' message received from server!")
                if self.plot_manager:
                    
                    cybot_orientation_rad = np.deg2rad(self.plot_manager.cybot_heading)
                    bot_x, bot_y, bot_z = self.plot_manager.cybot_position

                    hole_center_y = bot_y + HOLE_SIZE_M * np.cos(cybot_orientation_rad)
                    hole_center_x = bot_x + HOLE_SIZE_M * np.sin(cybot_orientation_rad)
                    
                    self.plot_manager._plot_2d_hole(hole_center_x, hole_center_y)
                else:
                    logging.warning("PlotManager not available to spawn hole.")
        
            elif line.startswith(MSG_SPAWN_BOUND):
                logging.info(f"'{MSG_SPAWN_BOUND}' message received from server!")
                if self.plot_manager:
                    
                    cybot_orientation_rad = np.deg2rad(self.plot_manager.cybot_heading)
                    bot_x, bot_y, bot_z = self.plot_manager.cybot_position
                    #bot_x, bot_y, _ = self.plot_manager.cybot_position . use this if we get problems
                    bound_center_y = bot_y + BOUND_SIZE_M * np.cos(cybot_orientation_rad)
                    bound_center_x = bot_x + BOUND_SIZE_M * np.sin(cybot_orientation_rad)
                    
                    self.plot_manager._plot_2d_bound(bound_center_x, bound_center_y)
                else:
                    logging.warning("PlotManager not available to spawn bound.")

            elif line.startswith(MSG_SPAWN_BUMP):
                logging.info(f"'{MSG_SPAWN_BUMP}' message received from server!")
                if self.plot_manager:
                    
                    cybot_orientation_rad = np.deg2rad(self.plot_manager.cybot_heading)
                    bot_x, bot_y, bot_z = self.plot_manager.cybot_position

                    bump_center_y = bot_y + (BUMP_SIZE_M+0.05) * np.cos(cybot_orientation_rad)
                    bump_center_x = bot_x + (BUMP_SIZE_M+0.05) * np.sin(cybot_orientation_rad)
                    
                    self.plot_manager._plot_2d_bump(bump_center_x, bump_center_y)
                else:
                    logging.warning("PlotManager not available to spawn bumped object.")

            else:
                if line: logging.info(f"CyBot Msg: {line}")
        except ValueError as e:
            logging.error(f"Error parsing data line '{line}': {e}")
        except Exception as e:
            logging.error(f"Unexpected error processing line '{line}': {e}")
    
    def _clear_plot_action(self):
        self.scan_data_points.clear()
        self.plot_manager.bound_plot_2d = None
        self.plot_manager.bound_line = None
        self.ir_data_points.clear()
        self.plot_manager.update_plots(self.scan_data_points, self.ir_data_points)
    
    def _start_scan_action(self):
        #self.scan_data_points.clear()
        #self.ir_data_points.clear()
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
                self.cmd_entry.delete(0, tk.END)
            else:
                logging.error(f"Failed to send manual command '{cmd}'.")
    
    def _send_manual_command_event(self, event):
        self._send_manual_command_action()

    def _save_map_action(self):
        if self.scan_data_points or self.ir_data_points:
            self.plot_manager.save_plots()
        else:
            logging.info("No scan data to save.")

    def _quit_app(self):
        if self._quitting: return # Already quitting
        logging.info("Quit action initiated.")
        self._quitting = True
        self.network_client._app_quitting = True # Inform network client

        if self.network_client.connected:
            #self.network_client.send_command(CMD_QUIT) # Attempt to send quit
            # Wait a very short moment for the command to potentially go out
            self.root.after(100, self._finalize_quit_step1)
        else:
            self._finalize_quit_step1()
            
    def _finalize_quit_step1(self):
        # Ensure network client disconnects fully
        # Disconnect might take a moment if it's in a blocking call,
        # though daemon threads should allow main to exit.
        # Forcing disconnect here from main thread.
        self.network_client.disconnect() # Explicitly disconnect
        self.root.after(50, self._finalize_quit_step2) # Proceed to destroy GUI

    def _finalize_quit_step2(self):
        self.root.quit()
        self.root.destroy()
        logging.info("Application closed.")

if __name__ == "__main__":
    root = tk.Tk()
    app = CyBotApp(root)
    root.protocol("WM_DELETE_WINDOW", app._quit_app)
    root.mainloop()