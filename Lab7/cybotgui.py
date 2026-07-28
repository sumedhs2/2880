import socket
import threading
import tkinter as tk
from tkinter import ttk
import time
import os
import numpy as np
import matplotlib.pyplot as plt
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
from mpl_toolkits.mplot3d import Axes3D

class CyBotClient3D:
    def __init__(self, root):
        self.root = root
        self.root.title("CyBot 3D Mapping GUI")

        self.host = "192.168.1.1"
        self.port = 288
        self.connected = False
        self.socket = None

        self.scan_data = []
        self.cybot_position = (0, 0, 0)  # Default CyBot position at origin (0, 0, 0)

        self.setup_gui()
        threading.Thread(target=self.connect_to_cybot, daemon=True).start()

    def setup_gui(self):
        frame = ttk.LabelFrame(self.root, text="Controls", padding=10)
        frame.grid(row=0, column=0, sticky="ew", padx=10, pady=5)

        self.conn_status = ttk.Label(frame, text="Disconnected", foreground="red")
        self.conn_status.grid(row=0, column=0, sticky="w")

        self.scan_btn = ttk.Button(frame, text="Start Scan", command=self.start_scan, state="disabled")
        self.scan_btn.grid(row=0, column=1, padx=5)

        self.quit_btn = ttk.Button(frame, text="Quit", command=self.quit_app)
        self.quit_btn.grid(row=0, column=2, padx=5)

        # 3D Plot
        plot_frame = ttk.Frame(self.root)
        plot_frame.grid(row=1, column=0, sticky="nsew", padx=10, pady=5)

        self.fig = plt.figure(figsize=(12, 8))

        # 3D Map
        self.ax_3d = self.fig.add_subplot(131, projection='3d')

        # 2D Map
        self.ax_2d = self.fig.add_subplot(132)

        # Radar Spike Map
        self.ax_radar = self.fig.add_subplot(133, projection='polar')

        self.canvas = FigureCanvasTkAgg(self.fig, master=plot_frame)
        self.canvas.get_tk_widget().pack(fill=tk.BOTH, expand=True)

        self.root.grid_rowconfigure(1, weight=1)
        self.root.grid_columnconfigure(0, weight=1)
        # --- Keyboard command input ---
        cmd_frame = ttk.LabelFrame(self.root, text="Manual Command Input", padding=10)
        cmd_frame.grid(row=2, column=0, sticky="ew", padx=10, pady=5)

        self.cmd_entry = ttk.Entry(cmd_frame, width=30)
        self.cmd_entry.grid(row=0, column=0, padx=5, sticky="ew")

        def send_command(event=None):
            cmd = self.cmd_entry.get().strip()
            if cmd and self.connected:
                try:
                    self.socket.sendall((cmd + "\n").encode('utf-8'))
                    self.cmd_entry.delete(0, tk.END)
                except Exception as e:
                    print(f"Error sending command: {e}")
                    self.conn_status.config(text="Disconnected", foreground="red")
                    self.connected = False

        send_btn = ttk.Button(cmd_frame, text="Send", command=send_command)
        send_btn.grid(row=0, column=1, padx=5)

        self.cmd_entry.bind("<Return>", send_command)

    def connect_to_cybot(self):
        try:
            self.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            self.socket.settimeout(50)
            self.socket.connect((self.host, self.port))
            self.connected = True
            self.update_connection(True)
        except Exception as e:
            self.update_connection(False)
            print(f"Connection failed: {e}")

    def update_connection(self, status):
        self.connected = status
        if status:
            self.conn_status.config(text="Connected", foreground="green")
            self.scan_btn.config(state="normal")
        else:
            self.conn_status.config(text="Disconnected", foreground="red")
            self.scan_btn.config(state="disabled")

    def start_scan(self):
        if self.connected:
            self.scan_data.clear()
            self.socket.sendall(b"scan\n")
            threading.Thread(target=self.listen_for_data, daemon=True).start()

    def listen_for_data(self):
        buffer = ""
        while self.connected:
            try:
                data = self.socket.recv(1024).decode()
                if not data:
                    self.update_connection(False)
                    break
                print(f"Data",{data})
                buffer += data
                while '\n' in buffer:
                    line, buffer = buffer.split('\n', 1)
                    line = line.strip()
                    if line == 'END':
                        self.plot_maps()
                         # Stop listening after processing the data
                    elif line.startswith('ANGLE'):
                        parts = line.split()
                        angle = float(parts[1])
                        dist = float(parts[3])/10.0
                        width = float(parts[5]) / 100.0  # convert cm to meters
                        # Only store angles within the 180-degree range
                        self.scan_data.append((angle, dist, width))
                    elif line.startswith('POS'):
                        # Expected format: POS x y theta
                        parts = line.split()
                        try:
                            x = float(parts[1])
                            y = float(parts[2])
                            theta = float(parts[3])
                            self.cybot_position = (x, y, theta)  # Update position
                            self.update_gui_position()
                        except ValueError:
                            print(f"Invalid position data: {line}")    
                        
            except Exception as e:
                print(f"Receive error: {e}")
                self.update_connection(False)
                break


    def update_gui_position(self):
        """Update the CyBot position on the 3D plot"""
        self.plot_maps()

    def plot_maps(self):
        # Clear all subplots
        self.ax_3d.clear()
        self.ax_2d.clear()
        self.ax_radar.clear()

        # Green floor in 3D
        self.ax_3d.plot_surface(
            np.array([[-3, 3], [-3, 3]]),
            np.array([[-3, -3], [3, 3]]),
            np.array([[0, 0], [0, 0]]),
            color='lightgreen', alpha=0.5
        )

        cybot_x, cybot_y, cybot_z = self.cybot_position
        self.ax_3d.scatter(cybot_x, cybot_y, cybot_z, color='blue', s=100, label="CyBot")

        for angle, dist, width in self.scan_data:
            theta = np.deg2rad(angle)
            x = dist * np.cos(theta) + cybot_x
            y = dist * np.sin(theta) + cybot_y
            z = 0
            dx = width
            dy = width
            dz = 0.12  # 12 cm tall cylinders

            self.ax_3d.bar3d(x - dx/2, y - dy/2, z, dx, dy, dz, shade=True, color='white', edgecolor='black')

        self.ax_3d.set_xlim(-3, 3)
        self.ax_3d.set_ylim(-3, 3)
        self.ax_3d.set_zlim(0, 0.5)
        self.ax_3d.set_xlabel('X (m)')
        self.ax_3d.set_ylabel('Y (m)')
        self.ax_3d.set_zlabel('Height (m)')
        self.ax_3d.set_title("CyBot 3D Mapping")
        self.ax_3d.view_init(elev=30, azim=120)
        self.ax_3d.legend()

        # --- Enhanced 2D Plot with Object Width ---
        for angle, dist, width in self.scan_data:
            theta = np.deg2rad(angle)
            center_x = dist * np.cos(theta) + cybot_x
            center_y = dist * np.sin(theta) + cybot_y

            # Get width vector (orthogonal to radial vector)
            dx = -width * np.sin(theta) / 2
            dy = width * np.cos(theta) / 2

            # Compute object footprint using Cartesian product (line between ends)
            x_coords = [center_x - dx, center_x + dx]
            y_coords = [center_y - dy, center_y + dy]

            self.ax_2d.plot(x_coords, y_coords, color='black', linewidth=4)
            self.ax_2d.plot(center_x, center_y, 'bo')  # mark center

        self.ax_2d.set_xlim(-3, 3)
        self.ax_2d.set_ylim(-3, 3)
        self.ax_2d.set_xlabel('X (m)')
        self.ax_2d.set_ylabel('Y (m)')
        self.ax_2d.set_title("CyBot 2D Map (with Widths)")

        # Radar plot unchanged
        for angle, dist, _ in self.scan_data:
            theta = np.deg2rad(angle)
            self.ax_radar.plot(theta, dist, 'r|', markersize=10)

        self.ax_radar.set_ylim(0, 3)
        self.ax_radar.set_title("Radar Spike Map")
        self.ax_radar.set_yticks([0, 1, 2, 3])
        self.ax_radar.set_theta_zero_location('N')
        self.ax_radar.set_theta_direction(-1)
        self.ax_radar.set_xlim(0, np.deg2rad(180))

        self.canvas.draw()

        # Save image
        try:
            filename = os.path.join(os.path.dirname(__file__), "cybot_3d_map.png")
            self.fig.savefig(filename)
            print(f"Saved 3D map to {filename}")
        except Exception as e:
            print(f"Error saving image: {e}")



    def quit_app(self):
        if self.connected:
            try:
                self.socket.sendall(b"quit\n")
                time.sleep(0.5)
                self.socket.close()
            except:
                pass
        self.root.quit()
        self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk()
    app = CyBotClient3D(root)
    root.mainloop()
