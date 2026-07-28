import tkinter as tk
from tkinter import ttk
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d import Axes3D
import threading
import pygame
import socket
import math
import os
os.environ['SDL_WINDOWID'] = ''  # Required for embedding on some systems

# --- Constants ---
SCALE = 100  # pixels per meter
CYBOT_RADIUS = int((45 / 2) * SCALE / 100.0)

# --- Pygame Setup (in a thread) ---
class PygameThread(threading.Thread):
    def __init__(self, embed_widget):
        super().__init__(daemon=True)
        self.embed_widget = embed_widget
        self.running = True
        self.cybot_pos = [400, 400]
        self.cybot_theta = 0
        self.scan_data = []

    def run(self):
        os.environ['SDL_WINDOWID'] = str(self.embed_widget.winfo_id())
        pygame.display.init()
        screen = pygame.display.set_mode((400, 400))
        clock = pygame.time.Clock()

        # Connect to CyBot
        def cybot_listener():
            HOST, PORT = "192.168.1.1", 288
            try:
                sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
                sock.connect((HOST, PORT))
                sock.sendall(b"scan\n")
                buffer = ""
                while self.running:
                    data = sock.recv(1024).decode()
                    if not data:
                        break
                    buffer += data
                    while '\n' in buffer:
                        line, buffer = buffer.split('\n', 1)
                        if line.startswith("POS"):
                            _, x, y, theta = line.split()
                            self.cybot_pos = [
                                200 + float(x) * SCALE,
                                200 - float(y) * SCALE
                            ]
                            self.cybot_theta = float(theta)
                        elif line.startswith("ANGLE"):
                            parts = line.split()
                            angle = float(parts[1])
                            dist = float(parts[3]) * SCALE / 10.0
                            width = float(parts[5]) * SCALE / 100.0
                            self.scan_data.append((angle, dist, width))
                        elif line.strip() == "END":
                            pass
            except Exception as e:
                print(f"Socket error: {e}")

        threading.Thread(target=cybot_listener, daemon=True).start()

        # Main Pygame loop
        while self.running:
            screen.fill((220, 220, 220))

            # Draw scanned objects
            for angle, dist, width in self.scan_data:
                theta_rad = math.radians(angle)
                x = self.cybot_pos[0] + dist * math.cos(theta_rad)
                y = self.cybot_pos[1] - dist * math.sin(theta_rad)
                pygame.draw.circle(screen, (0, 0, 0), (int(x), int(y)), int(width / 2))

            # Draw CyBot
            pygame.draw.circle(screen, (0, 0, 255), (int(self.cybot_pos[0]), int(self.cybot_pos[1])), CYBOT_RADIUS)

            pygame.display.flip()
            clock.tick(30)

        pygame.quit()

# --- Tkinter GUI ---
class CyBotGUI(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("CyBot Mapping GUI")

        # --- 3D Static View (matplotlib) ---
        frame_3d = ttk.Frame(self)
        frame_3d.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)

        fig = plt.figure(figsize=(5, 5))
        ax = fig.add_subplot(111, projection='3d')
        ax.set_xlim([-1, 1])
        ax.set_ylim([-1, 1])
        ax.set_zlim([0, 1])
        ax.set_title("Static 3D Map")

        # Example static object
        ax.bar3d(0, 0, 0, 0.15, 0.15, 0.12, color='gray')

        canvas = FigureCanvasTkAgg(fig, master=frame_3d)
        canvas.draw()
        canvas.get_tk_widget().pack(fill=tk.BOTH, expand=True)

        # --- 2D Live View (Pygame) ---
        frame_2d = ttk.Frame(self, width=400, height=400)
        frame_2d.pack(side=tk.RIGHT, padx=5, pady=5)

        pygame_thread = PygameThread(embed_widget=frame_2d)
        pygame_thread.start()

        self.protocol("WM_DELETE_WINDOW", self.quit_app)
        self.pygame_thread = pygame_thread

    def quit_app(self):
        self.pygame_thread.running = False
        self.destroy()

if __name__ == "__main__":
    app = CyBotGUI()
    app.mainloop()
