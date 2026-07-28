import socket
import threading
import time
import random
import math

# Settings
HOST = '0.0.0.0'
PORT = 288

def handle_client(conn, addr):
    print(f"[SERVER] Connected by {addr}")
    conn.settimeout(10)

    # CyBot simulated state
    start_time = time.time()
    try:
        def send_position_loop():
            while True:
                elapsed = time.time() - start_time
                # Move in a slow circle with radius ~0.2m
                x = 0.2 * math.cos(elapsed / 5)
                y = 0.2 * math.sin(elapsed / 5)
                theta = (elapsed * 30) % 360  # Simulate heading in degrees
                pos_message = f"POS {x:.2f} {y:.2f} {theta:.2f}\n"
                try:
                    conn.sendall(pos_message.encode())
                except:
                    break
                time.sleep(1)

        threading.Thread(target=send_position_loop, daemon=True).start()

        while True:
            data = conn.recv(1024)
            if not data:
                break

            command = data.decode().strip().lower()
            print(f"[SERVER] Received command: {command}")

            if command == "scan":
                for angle in range(0, 181, 5):
                    dist = random.uniform(0.5, 2.5)
                    width = random.choice([5, 10, 15]) + random.uniform(-2, 2)
                    message = f"ANGLE {angle} DIST {dist:.2f} WIDTH {width:.2f}\n"
                    conn.sendall(message.encode())
                    time.sleep(0.05)
                conn.sendall(b"END\n")
                print("[SERVER] Scan sent")

            elif command == "quit":
                print("[SERVER] Quit command received. Closing connection.")
                break

            else:
                conn.sendall(b"Unknown command\n")

    except socket.timeout:
        print("[SERVER] Connection timed out")
    except Exception as e:
        print(f"[SERVER] Error: {e}")
    finally:
        conn.close()
        print(f"[SERVER] Disconnected from {addr}")

def start_server():
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as server_socket:
        server_socket.bind((HOST, PORT))
        server_socket.listen()
        print(f"[SERVER] Listening on {HOST}:{PORT}")
        while True:
            conn, addr = server_socket.accept()
            client_thread = threading.Thread(target=handle_client, args=(conn, addr))
            client_thread.start()

if __name__ == "__main__":
    start_server()
