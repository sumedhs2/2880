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
        self.cybot_artist = None  # To store the CyBot 3D representation
        self.objects_artists = []  # To store object representations
        self.cybot_2d_artist = None  # For 2D view
        self.scan_lines_artists = []  # For 2D scan lines
        self.initialize_plots()
        threading.Thread(target=self.connect_to_cybot, daemon=True).start()
    def plot_maps(self):
        """Plot or update the maps with minimal redraw"""
        # Only clear and recreate plots if necessary (e.g., first run or major changes)
        if not hasattr(self, 'plots_initialized'):
            self.initialize_plots()
            self.plots_initialized = True
        else:
            self.update_plots()
            
        self.canvas.draw()

    def initialize_plots(self):
        """Initial plot setup (called once)"""
        # Clear all subplots
        self.ax_3d.clear()
        self.ax_2d.clear()
        self.ax_radar.clear()

        # --- Green floor in 3D ---
        self.ax_3d.plot_surface(
            np.array([[-3, 3], [-3, 3]]),
            np.array([[-3, -3], [3, 3]]),
            np.array([[0, 0], [0, 0]]),
            color='lightgreen', alpha=0.5
        )

        # Create initial CyBot representation
        cybot_x, cybot_y, cybot_z = self.cybot_position
        self.cybot_artist = self.ax_3d.scatter([cybot_x], [cybot_y], [cybot_z], 
                                             color='blue', s=100, label="CyBot")

        # Initialize empty object representations
        self.objects_artists = []
        
        # Set up 2D view
        self.cybot_2d_artist, = self.ax_2d.plot([cybot_x], [cybot_y], 'bo', markersize=10)
        self.scan_lines_artists = []
        
        # Set labels and titles (only need to do this once)
        self.ax_3d.set_xlabel('X (m)')
        self.ax_3d.set_ylabel('Y (m)')
        self.ax_3d.set_zlabel('Height (m)')
        self.ax_3d.set_title("CyBot 3D Mapping")
        self.ax_3d.view_init(elev=30, azim=120)
        self.ax_3d.legend()

        self.ax_2d.set_xlabel('X (m)')
        self.ax_2d.set_ylabel('Y (m)')
        self.ax_2d.set_title("CyBot 2D Top-Down Map")

        self.ax_radar.set_ylim(0, 3)
        self.ax_radar.set_title("Radar Spike Map")
        self.ax_radar.set_yticks([0, 1, 2, 3])
        self.ax_radar.set_theta_zero_location('N')
        self.ax_radar.set_theta_direction(-1)
        self.ax_radar.set_xlim(0, np.deg2rad(180))

    def update_plots(self):
        """Update existing plot elements instead of redrawing everything"""
        cybot_x, cybot_y, cybot_z = self.cybot_position
        
        # Update CyBot position in 3D
        self.cybot_artist._offsets3d = ([cybot_x], [cybot_y], [cybot_z])
        
        # Update 3D view limits to follow CyBot
        self.ax_3d.set_xlim(cybot_x - 3, cybot_x + 3)
        self.ax_3d.set_ylim(cybot_y - 3, cybot_y + 3)
        
        # Update objects in 3D view
        self.update_3d_objects()
        
        # Update 2D view
        self.update_2d_view()
        
        # Update radar view
        self.update_radar_view()

    def update_3d_objects(self):
        """Update 3D object representations"""
        cybot_x, cybot_y, _ = self.cybot_position
        
        # Remove old objects
        for artist in self.objects_artists:
            artist.remove()
        self.objects_artists = []
        
        # Add new objects
        if self.scan_data:
            for angle, dist, width in self.scan_data:
                theta = np.deg2rad(angle)
                x = dist * np.cos(theta) + cybot_x
                y = dist * np.sin(theta) + cybot_y
                z = 0
                dx = dy = width
                dz = 0.12
                
                artist = self.ax_3d.bar3d(x - dx/2, y - dy/2, z, dx, dy, dz, 
                                        shade=True, color='white', edgecolor='black')
                self.objects_artists.append(artist)

    def update_2d_view(self):
        """Update 2D top-down view"""
        cybot_x, cybot_y, _ = self.cybot_position
        
        # Update CyBot position
        self.cybot_2d_artist.set_data([cybot_x], [cybot_y])
        
        # Remove old scan lines
        for artist in self.scan_lines_artists:
            artist.remove()
        self.scan_lines_artists = []
        
        # Add new scan lines
        if self.scan_data:
            for angle, dist, width in self.scan_data:
                theta = np.deg2rad(angle)
                center_x = dist * np.cos(theta) + cybot_x
                center_y = dist * np.sin(theta) + cybot_y
                dx = -width * np.sin(theta) / 2
                dy = width * np.cos(theta) / 2
                
                artist, = self.ax_2d.plot(
                    [center_x - dx, center_x + dx],
                    [center_y - dy, center_y + dy],
                    color='black', linewidth=4
                )
                self.scan_lines_artists.append(artist)
        
        # Update view limits
        self.ax_2d.set_xlim(cybot_x - 3, cybot_x + 3)
        self.ax_2d.set_ylim(cybot_y - 3, cybot_y + 3)

    def update_radar_view(self):
        """Update radar view"""
        self.ax_radar.clear()
        if self.scan_data:
            for angle, dist, _ in self.scan_data:
                theta = np.deg2rad(angle)
                self.ax_radar.plot(theta, dist, 'r|', markersize=10)
        
        self.ax_radar.set_ylim(0, 3)
        self.ax_radar.set_title("Radar Spike Map")
        self.ax_radar.set_yticks([0, 1, 2, 3])
        self.ax_radar.set_theta_zero_location('N')
        self.ax_radar.set_theta_direction(-1)
        self.ax_radar.set_xlim(0, np.deg2rad(180))

    def update_gui_position(self):
        """Update the CyBot position on the plots"""
        self.update_plots()
        self.canvas.draw_idle()  # More efficient than full draw()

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
'''
'''
