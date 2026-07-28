import tkinter as tk
from tkinter import ttk
import matplotlib.pyplot as plt
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
from mpl_toolkits.mplot3d import Axes3D
import socket
import threading
import time
import random  # For testing without actual data

# Constants
ROBOT_IP = "192.168.1.1"
ROBOT_PORT = 288
UPDATE_INTERVAL = 1  # Seconds
EXPIRATION_TIME = 14  # Seconds

# Global variables
object_list = []  # List of objects with their positions and timestamps
lock = threading.Lock()  # For thread-safe access to object_list


class Object:
    """Represents an object detected by the robot."""
    def __init__(self, x, y, z=0):
        self.x = x
        self.y = y
        self.z = z
        self.timestamp = time.time()


def receive_data():
    """Continuously receive data from the robot and update the object list."""
    global object_list

    try:
        # Connect to the robot
        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        sock.connect((ROBOT_IP, ROBOT_PORT))
        print("Connected to the robot at", ROBOT_IP, "on port", ROBOT_PORT)

        while True:
            # Receive data from the robot
            data = sock.recv(1024).decode()
            if data:
                print("Received:", data)  # Debugging

                # Parse the data (assume format: "x,y,z")
                try:
                    x, y, z = map(float, data.split(","))
                    with lock:
                        object_list.append(Object(x, y, z))
                except ValueError:
                    print("Invalid data format:", data)

            # Sleep for the update interval
            time.sleep(UPDATE_INTERVAL)

    except Exception as e:
        print("Error:", e)


def update_plot():
    """Update the 2D and 3D plots with the current object list."""
    global object_list

    # Clear expired objects
    current_time = time.time()
    with lock:
        object_list = [obj for obj in object_list if current_time - obj.timestamp <= EXPIRATION_TIME]

    # Extract positions
    x_vals = [obj.x for obj in object_list]
    y_vals = [obj.y for obj in object_list]
    z_vals = [obj.z for obj in object_list]

    # Update 2D plot
    ax2d.clear()
    ax2d.scatter(x_vals, y_vals, c="blue", label="Objects")
    ax2d.set_title("2D Map")
    ax2d.set_xlabel("X (cm)")
    ax2d.set_ylabel("Y (cm)")
    ax2d.legend()

    # Update radar spike plot
    ax_radar.clear()
    angles = [random.uniform(0, 360) for _ in x_vals]  # Simulate angles for radar
    ax_radar.scatter(angles, x_vals, c="red", label="Radar Spikes")
    ax_radar.set_title("Radar Spike Plot")
    ax_radar.set_xlabel("Angle (degrees)")
    ax_radar.set_ylabel("Distance (cm)")
    ax_radar.legend()

    # Update 3D plot
    ax3d.clear()
    ax3d.scatter(x_vals, y_vals, z_vals, c="green", label="Objects")
    ax3d.set_title("3D Map")
    ax3d.set_xlabel("X (cm)")
    ax3d.set_ylabel("Y (cm)")
    ax3d.set_zlabel("Z (cm)")
    ax3d.legend()

    # Redraw the canvas
    canvas.draw()

    # Schedule the next update
    root.after(int(UPDATE_INTERVAL * 1000), update_plot)


# Create the GUI
root = tk.Tk()
root.title("Robot Mapping GUI")

# Create a frame for the plots
frame = ttk.Frame(root)
frame.pack(fill=tk.BOTH, expand=True)

# Create the 2D plot
fig, (ax2d, ax_radar) = plt.subplots(1, 2, figsize=(10, 5))
canvas = FigureCanvasTkAgg(fig, master=frame)
canvas.get_tk_widget().pack(fill=tk.BOTH, expand=True)

# Create the 3D plot
fig3d = plt.figure(figsize=(5, 5))
ax3d = fig3d.add_subplot(111, projection="3d")
canvas3d = FigureCanvasTkAgg(fig3d, master=frame)
canvas3d.get_tk_widget().pack(fill=tk.BOTH, expand=True)

# Start the data reception thread
thread = threading.Thread(target=receive_data, daemon=True)
thread.start()

# Start the plot update loop
update_plot()

# Run the GUI
root.mainloop()