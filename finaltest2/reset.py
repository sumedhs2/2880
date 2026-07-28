import socket
import threading
import math
import time
import pygame
from pygame.locals import *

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
        self.scan_active = False
        
        # Initialize pygame
        self.init_pygame()
        
        # Start network thread
        threading.Thread(target=self.connect_to_cybot, daemon=True).start()
        
        # Main loop
        self.running = True
        self.main_loop()

    def init_pygame(self):
        pygame.init()
        self.screen = pygame.display.set_mode((800, 600))
        pygame.display.set_caption("CyBot 2D Control")
        
        # Colors
        self.BLACK = (0, 0, 0)
        self.WHITE = (255, 255, 255)
        self.RED = (255, 0, 0)
        self.GREEN = (0, 255, 0)
        self.BLUE = (0, 0, 255)
        self.GRAY = (100, 100, 100)
        self.LIGHT_BLUE = (100, 100, 255)
        self.SCAN_COLOR = (255, 165, 0)  # Orange for scan objects
        
        # View settings
        self.zoom = 50  # pixels per meter
        self.view_offset = [400, 300]  # center of screen
        
        # Font for status display
        self.font = pygame.font.SysFont('Arial', 20)
        
        # 2D view elements
        self.trail_points = []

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

    def send_command(self, cmd):
        if self.connected and not self.scan_active:  # Don't send commands during scan
            try:
                self.socket.sendall((cmd + "\n").encode('utf-8'))
                print(f"Sent command: {cmd}")
            except Exception as e:
                print(f"Error sending command: {e}")
                self.connected = False

    def start_scan(self):
        if self.connected:
            self.scan_data.clear()
            self.scan_active = True
            try:
                self.socket.sendall(b"scan\n")
                print("Started scan")
            except Exception as e:
                print(f"Error starting scan: {e}")
                self.connected = False
                self.scan_active = False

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
                    print(f"Received: {line}")  # Debug print
                    
                    if line == 'END':
                        self.scan_active = False
                        print("Scan completed")
                    elif line.startswith('POS'):
                        if not self.scan_active:  # Only process position updates when not scanning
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
                            width = float(parts[5]) / 100.0  # Convert to meters
                            
                            # Round width to nearest 5, 10, or 15 cm
                            rounded_width = round(width * 20) / 20  # Round to nearest 0.05m (5cm)
                            # Ensure it's exactly 5, 10, or 15 cm
                            if rounded_width < 0.075:  # Below 7.5cm -> 5cm
                                rounded_width = 0.05
                            elif rounded_width < 0.125:  # Below 12.5cm -> 10cm
                                rounded_width = 0.10
                            else:  # 15cm
                                rounded_width = 0.15
                            
                            self.scan_data.append((angle, dist, rounded_width))
                        except (ValueError, IndexError):
                            print(f"Invalid scan data: {line}")
                            
            except Exception as e:
                print(f"Receive error: {e}")
                self.connected = False
                self.scan_active = False
                break

    def update_position(self, dt):
        """Smoothly interpolate toward target position"""
        if self.scan_active:
            return  # Don't update position during scan
            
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

    def render(self):
        """Render the 2D view"""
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
        
        # Draw scan data (prioritized)
        self.draw_scan_data()
        
        # Draw CyBot
        self.draw_cybot(x, y, theta)
        
        # Draw status information
        self.draw_status()
        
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
        """Draw IR scan data as cylinders with rounded widths"""
        if not self.scan_data:
            return
            
        x, y, theta = self.cybot_position
        
        for angle, dist, width in self.scan_data:
            rad_angle = math.radians(angle + theta)
            end_x = x + dist * math.cos(rad_angle)
            end_y = y + dist * math.sin(rad_angle)
            
            # Convert to screen coordinates
            screen_x = end_x * self.zoom + self.view_offset[0]
            screen_y = end_y * self.zoom + self.view_offset[1]
            radius = int(width * self.zoom / 2)
            
            # Draw cylinder (as a circle in 2D)
            pygame.draw.circle(self.screen, self.SCAN_COLOR, (int(screen_x), int(screen_y)), radius)
            
            # Draw outline
            pygame.draw.circle(self.screen, self.RED, (int(screen_x), int(screen_y)), radius, 1)
            
            # Label the width
            width_text = self.font.render(f"{width*100:.0f}cm", True, self.WHITE)
            text_rect = width_text.get_rect(center=(int(screen_x), int(screen_y) - radius - 10))
            self.screen.blit(width_text, text_rect)

    def draw_status(self):
        """Draw connection status and controls information"""
        status_color = self.GREEN if self.connected else self.RED
        status_text = "Connected" if self.connected else "Disconnected"
        
        # Connection status
        status_surface = self.font.render(f"Status: {status_text}", True, status_color)
        self.screen.blit(status_surface, (10, 10))
        
        # Position information
        x, y, theta = self.cybot_position
        pos_surface = self.font.render(f"Position: X={x:.2f}m, Y={y:.2f}m, θ={theta:.1f}°", True, self.WHITE)
        self.screen.blit(pos_surface, (10, 40))
        
        # Scan status
        scan_status = "Active" if self.scan_active else "Inactive"
        scan_color = self.SCAN_COLOR if self.scan_active else self.GRAY
        scan_surface = self.font.render(f"Scan: {scan_status}", True, scan_color)
        self.screen.blit(scan_surface, (10, 70))
        
        # Controls information
        controls_surface = self.font.render(
            "Controls: S=Scan, Arrows=Move, +/-=Zoom, ESC=Quit", 
            True, self.WHITE
        )
        self.screen.blit(controls_surface, (10, 100))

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
                    elif event.key == pygame.K_s:
                        self.start_scan()
                    elif event.key == pygame.K_PLUS or event.key == pygame.K_EQUALS:
                        self.zoom *= 1.1  # Zoom in
                    elif event.key == pygame.K_MINUS:
                        self.zoom /= 1.1  # Zoom out
                    # Movement commands (only if not scanning)
                    elif not self.scan_active:
                        if event.key == pygame.K_UP:
                            self.send_command("w")  # Forward
                        elif event.key == pygame.K_DOWN:
                            self.send_command("s")  # Backward
                        elif event.key == pygame.K_LEFT:
                            self.send_command("a")  # Left
                        elif event.key == pygame.K_RIGHT:
                            self.send_command("d")  # Right
            
            # Calculate delta time
            current_time = time.time()
            dt = current_time - last_time
            last_time = current_time
            
            # Update position (only if not scanning)
            if not self.scan_active:
                self.update_position(dt)
            
            # Render
            self.render()
            
            # Cap at 60 FPS
            clock.tick(60)
        
        # Clean up
        pygame.quit()
        if self.connected:
            self.socket.close()

if __name__ == "__main__":
    client = CyBotClient()
