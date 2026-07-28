import socket
import threading
import math
import time
import numpy as np
from direct.showbase.ShowBase import ShowBase
from direct.task import Task
from panda3d.core import *
import pygame
from pygame import gfxdraw

class CyBotClient:
    def __init__(self):
        # Network settings
        self.host = "192.168.1.1"
        self.port = 288
        self.connected = False
        self.socket = None
        
        # Data storage
        self.scan_data = []
        self.cybot_position = [0.0, 0.0, 0.0]  # x, y, theta (degrees)
        self.target_position = [0.0, 0.0, 0.0]
        self.position_history = []
        self.movement_speed = 0.0
        self.last_update_time = time.time()
        
        # Initialize both renderers
        self.init_pygame()
        self.panda_app = Panda3DApp()
        self.panda_app.cybot_client = self
        
        # Start network thread
        threading.Thread(target=self.connect_to_cybot, daemon=True).start()
        
        # Main loop
        self.running = True
        self.main_loop()

    def init_pygame(self):
        pygame.init()
        self.screen = pygame.display.set_mode((800, 600))
        pygame.display.set_caption("CyBot 2D View")
        
        # Colors
        self.BLACK = (0, 0, 0)
        self.WHITE = (255, 255, 255)
        self.RED = (255, 0, 0)
        self.GREEN = (0, 255, 0)
        self.BLUE = (0, 0, 255)
        self.GRAY = (100, 100, 100)
        self.LIGHT_BLUE = (100, 100, 255)
        
        # View settings
        self.zoom = 50  # pixels per meter
        self.view_offset = [400, 300]  # center of screen
        
        # 2D view elements
        self.trail_points = []
        self.scan_lines = []

    def connect_to_cybot(self):
        while True:
            try:
                self.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
                self.socket.settimeout(50)
                self.socket.connect((self.host, self.port))
                self.connected = True
                print("Connected to CyBot")
                threading.Thread(target=self.listen_for_data, daemon=True).start()
                break
            except Exception as e:
                print(f"Connection failed: {e}")
                time.sleep(5)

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
                    self.connected = False
                    break
                
                buffer += data
                while '\n' in buffer:
                    line, buffer = buffer.split('\n', 1)
                    line = line.strip()
                    
                    if line.startswith('POS'):
                        parts = line.split()
                        try:
                            x = float(parts[1])
                            y = float(parts[2])
                            theta = float(parts[3])
                            
                            # Update target position
                            self.target_position = [x, y, theta]
                            
                            # Calculate movement speed
                            now = time.time()
                            if self.position_history:
                                prev_x, prev_y, prev_time = self.position_history[-1]
                                dx = x - prev_x
                                dy = y - prev_y
                                dist = math.sqrt(dx**2 + dy**2)
                                dt = now - prev_time
                                if dt > 0:
                                    self.movement_speed = dist / dt
                            
                            self.position_history.append((x, y, now))
                            if len(self.position_history) > 10:
                                self.position_history.pop(0)
                                
                        except (ValueError, IndexError):
                            print(f"Invalid position data: {line}")
                    
                    elif line.startswith('ANGLE'):
                        parts = line.split()
                        try:
                            angle = float(parts[1])
                            dist = float(parts[3]) / 10.0  # Convert to meters
                            width = float(parts[5]) / 100.0
                            self.scan_data.append((angle, dist, width))
                        except (ValueError, IndexError):
                            print(f"Invalid scan data: {line}")
                            
            except Exception as e:
                print(f"Receive error: {e}")
                self.connected = False
                break

    def update_position(self, dt):
        """Smoothly interpolate toward target position"""
        x, y, theta = self.cybot_position
        tx, ty, ttheta = self.target_position
        
        # Calculate distance to target
        distance = math.sqrt((tx-x)**2 + (ty-y)**2)
        
        # If we're close enough, snap to target
        if distance < 0.01:  # 1 cm threshold
            self.cybot_position = self.target_position.copy()
        else:
            # Smooth interpolation based on movement speed
            interpolation_factor = min(0.3, 0.1 + self.movement_speed * 0.05)
            self.cybot_position[0] = x + (tx - x) * interpolation_factor
            self.cybot_position[1] = y + (ty - y) * interpolation_factor
            self.cybot_position[2] = theta + (ttheta - theta) * interpolation_factor
            
            # Add point to movement trail
            self.trail_points.append((self.cybot_position[0], self.cybot_position[1]))
            if len(self.trail_points) > 100:  # Limit trail length
                self.trail_points.pop(0)

    def render_pygame(self):
        """Render 2D view with Pygame (no OpenGL)"""
        self.screen.fill(self.BLACK)
        
        x, y, theta = self.cybot_position
        
        # Calculate view center (follow CyBot with some smoothing)
        target_center = [x * self.zoom + self.view_offset[0], 
                         y * self.zoom + self.view_offset[1]]
        current_center = [self.view_offset[0], self.view_offset[1]]
        
        # Smoothly move view towards target
        self.view_offset[0] += (target_center[0] - current_center[0]) * 0.1
        self.view_offset[1] += (target_center[1] - current_center[1]) * 0.1
        
        # Draw grid
        self.draw_grid()
        
        # Draw movement trail
        if len(self.trail_points) > 1:
            points = []
            for tx, ty in self.trail_points:
                px = tx * self.zoom + self.view_offset[0]
                py = ty * self.zoom + self.view_offset[1]
                points.append((int(px), int(py)))
            
            pygame.draw.lines(self.screen, self.LIGHT_BLUE, False, points, 2)
        
        # Draw scan data
        self.draw_scan_data()
        
        # Draw CyBot
        self.draw_cybot(x, y, theta)
        
        pygame.display.flip()

    def draw_grid(self):
        """Draw a grid centered on the current view"""
        width, height = self.screen.get_size()
        
        # Calculate grid origin based on view offset
        origin_x = self.view_offset[0] % self.zoom
        origin_y = self.view_offset[1] % self.zoom
        
        # Draw vertical lines
        for x in range(int(origin_x - self.zoom), width, self.zoom):
            pygame.draw.line(self.screen, self.GRAY, (x, 0), (x, height), 1)
        
        # Draw horizontal lines
        for y in range(int(origin_y - self.zoom), height, self.zoom):
            pygame.draw.line(self.screen, self.GRAY, (0, y), (width, y), 1)
        
        # Draw axes
        center_x = self.view_offset[0]
        center_y = self.view_offset[1]
        pygame.draw.line(self.screen, self.RED, (center_x, 0), (center_x, height), 2)
        pygame.draw.line(self.screen, self.GREEN, (0, center_y), (width, center_y), 2)

    def draw_cybot(self, x, y, theta):
        """Draw the CyBot as a triangle"""
        # Convert world coordinates to screen coordinates
        screen_x = x * self.zoom + self.view_offset[0]
        screen_y = y * self.zoom + self.view_offset[1]
        
        # Calculate triangle points
        angle_rad = math.radians(theta)
        forward = [math.cos(angle_rad), math.sin(angle_rad)]
        right = [math.cos(angle_rad + math.pi/2), math.sin(angle_rad + math.pi/2)]
        
        size = 15  # pixels
        points = [
            (screen_x + forward[0] * size, screen_y + forward[1] * size),
            (screen_x - forward[0] * size/2 + right[0] * size/2, 
             screen_y - forward[1] * size/2 + right[1] * size/2),
            (screen_x - forward[0] * size/2 - right[0] * size/2, 
             screen_y - forward[1] * size/2 - right[1] * size/2)
        ]
        
        # Draw filled triangle
        pygame.draw.polygon(self.screen, self.BLUE, points)
        
        # Draw outline
        pygame.draw.polygon(self.screen, self.WHITE, points, 1)

    def draw_scan_data(self):
        """Draw IR scan data as lines"""
        if not self.scan_data:
            return
            
        x, y, theta = self.cybot_position
        
        for angle, dist, width in self.scan_data:
            rad_angle = math.radians(angle + theta)
            end_x = x + dist * math.cos(rad_angle)
            end_y = y + dist * math.sin(rad_angle)
            
            # Calculate perpendicular vector for width
            perp_x = -width/2 * math.sin(rad_angle)
            perp_y = width/2 * math.cos(rad_angle)
            
            # Convert to screen coordinates
            start_x = x * self.zoom + self.view_offset[0]
            start_y = y * self.zoom + self.view_offset[1]
            end1_x = (end_x - perp_x) * self.zoom + self.view_offset[0]
            end1_y = (end_y - perp_y) * self.zoom + self.view_offset[1]
            end2_x = (end_x + perp_x) * self.zoom + self.view_offset[0]
            end2_y = (end_y + perp_y) * self.zoom + self.view_offset[1]
            
            # Draw scan line
            pygame.draw.line(self.screen, self.RED, (end1_x, end1_y), (end2_x, end2_y), 2)

    def main_loop(self):
        clock = pygame.time.Clock()
        last_time = time.time()
        
        while self.running:
            # Handle events
            for event in pygame.event.get():
                if event.type == pygame.QUIT:
                    self.running = False
                elif event.type == pygame.KEYDOWN:
                    if event.key == pygame.K_ESCAPE:
                        self.running = False
                    elif event.key == pygame.K_s and self.connected:
                        self.start_scan()
                    elif event.key == pygame.K_PLUS or event.key == pygame.K_EQUALS:
                        self.zoom *= 1.1  # Zoom in
                    elif event.key == pygame.K_MINUS:
                        self.zoom /= 1.1  # Zoom out
            
            # Calculate delta time
            current_time = time.time()
            dt = current_time - last_time
            last_time = current_time
            
            # Update position
            self.update_position(dt)
            
            # Render
            self.render_pygame()
            self.panda_app.taskMgr.step()
            
            # Cap at 60 FPS
            clock.tick(60)
        
        # Clean up
        pygame.quit()
        if self.connected:
            self.socket.close()

class Panda3DApp(ShowBase):
    def __init__(self):
        ShowBase.__init__(self)
        
        # Set up 3D scene
        self.disableMouse()
        self.setBackgroundColor(0.1, 0.1, 0.1, 1)
        
        # Create CyBot model
        self.cybot = self.loader.loadModel("models/box")
        self.cybot.setScale(0.3, 0.3, 0.2)
        self.cybot.setColor(0, 0, 1, 1)
        self.cybot.reparentTo(self.render)
        
        # Create floor grid
        self.grid = self.create_grid()
      #  self.grid.reparentTo(self.render)
        
        # Create scan data visualization
        self.scan_nodes = []
        
        # Task for updating
        self.taskMgr.add(self.update, "update")

    def create_grid(self):
        """Create a grid for the floor"""
        grid = self.render.attachNewNode("grid")
        lines = LineSegs()
        lines.setColor(0.5, 0.5, 0.5, 1)
        lines.setThickness(1)
        
        # Create grid lines
        for x in range(-20, 21, 1):
            lines.moveTo(x, -20, 0)
            lines.drawTo(x, 20, 0)
        
        for y in range(-20, 21, 1):
            lines.moveTo(-20, y, 0)
            lines.drawTo(20, y, 0)
        
        # Create axes
        lines.setColor(1, 0, 0, 1)
        lines.moveTo(-20, 0, 0)
        lines.drawTo(20, 0, 0)
        
        lines.setColor(0, 1, 0, 1)
        lines.moveTo(0, -20, 0)
        lines.drawTo(0, 20, 0)
        
        return lines.create()

    def update(self, task):
        """Update 3D view based on current data"""
        if not hasattr(self, 'cybot_client'):
            return task.cont
        
        # Update CyBot position
        x, y, theta = self.cybot_client.cybot_position
        self.cybot.setPos(x, y, 0.1)
        self.cybot.setH(theta)
        
        # Update camera to follow CyBot
        self.camera.setPos(x - 3, y - 3, 2)
        self.camera.lookAt(x, y, 0)
        
        # Update scan data visualization
        self.update_scan_data(x, y, theta)
        
        return task.cont

    def update_scan_data(self, cybot_x, cybot_y, cybot_theta):
        """Update 3D representation of scan data"""
        # Remove old scan nodes
        for node in self.scan_nodes:
            node.removeNode()
        self.scan_nodes = []
        
        # Create new scan nodes
        if hasattr(self, 'cybot_client') and self.cybot_client.scan_data:
            for angle, dist, width in self.cybot_client.scan_data:
                # Calculate object position
                rad_angle = math.radians(angle + cybot_theta)
                x = cybot_x + dist * math.cos(rad_angle)
                y = cybot_y + dist * math.sin(rad_angle)
                
                # Create object representation
                obj = self.loader.loadModel("models/box")
                obj.setScale(width, width, 0.1)
                obj.setPos(x, y, 0.05)
                obj.setColor(1, 1, 1, 1)
                obj.reparentTo(self.render)
                self.scan_nodes.append(obj)

if __name__ == "__main__":
    client = CyBotClient()
