# Updated CyBot Client GUI (3D Mapping)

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

        self.fig = plt.figure(figsize=(8,6))
        self.ax = self.fig.add_subplot(111, projection='3d')
        self.canvas = FigureCanvasTkAgg(self.fig, master=plot_frame)
        self.canvas.get_tk_widget().pack(fill=tk.BOTH, expand=True)

        self.root.grid_rowconfigure(1, weight=1)
        self.root.grid_columnconfigure(0, weight=1)

    def connect_to_cybot(self):
        try:
            self.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            self.socket.settimeout(5)
            self.socket.connect((self.host, self.port))
            self.connected = True
            self.update_connection(True)
            threading.Thread(target=self.listen_for_data, daemon=True).start()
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

    def listen_for_data(self):
        buffer = ""
        while self.connected:
            try:
                data = self.socket.recv(1024).decode()
                if not data:
                    self.update_connection(False)
                    break
                buffer += data
                while '\n' in buffer:
                    line, buffer = buffer.split('\n', 1)
                    line = line.strip()
                    if line == "END":
                        self.plot_3d_scan()
                    elif line.startswith("ANGLE"):
                        parts = line.split()
                        angle = float(parts[1])
                        dist = float(parts[3])
                        width = float(parts[5]) / 100.0  # convert cm to meters
                        self.scan_data.append((angle, dist, width))
            except Exception as e:
                print(f"Receive error: {e}")
                self.update_connection(False)
                break

    def plot_3d_scan(self):
        self.ax.clear()

        # Draw green floor
        self.ax.plot_surface(
            np.array([[ -3, 3 ], [ -3, 3 ]]),
            np.array([[ -3, -3 ], [ 3, 3 ]]),
            np.array([[0,0],[0,0]]),
            color='lightgreen', alpha=0.5
        )

        # Draw robot
        self.ax.scatter(0, 0, 0.1, color='blue', s=100, label="CyBot")

        for angle, dist, width in self.scan_data:
            theta = np.deg2rad(angle)
            x = dist * np.cos(theta)
            y = dist * np.sin(theta)
            z = 0
            dx = width
            dy = width
            dz = 0.12  # 12 cm fixed height

            self.ax.bar3d(x-dx/2, y-dy/2, z, dx, dy, dz, shade=True, color='white', edgecolor='black')

        self.ax.set_xlim(-3, 3)
        self.ax.set_ylim(-3, 3)
        self.ax.set_zlim(0, 0.5)
        self.ax.set_xlabel('X (m)')
        self.ax.set_ylabel('Y (m)')
        self.ax.set_zlabel('Height (m)')
        self.ax.set_title("CyBot 3D Mapping")
        self.ax.view_init(elev=30, azim=120)
        self.ax.legend()

        self.canvas.draw()

        # Save
        try:
            filename = os.path.join(os.path.dirname(__file__), "cybot_3d_map.png")
            self.fig.savefig(filename)
            print(f"Saved 3D map to {filename}")
        except:
            print("Error saving image.")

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
