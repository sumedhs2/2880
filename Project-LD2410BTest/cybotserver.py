# Updated Fake CyBot Server (with WIDTH field!)

import socket
import threading
import time
import random

HOST = '0.0.0.0'
PORT = 288

def handle_client(conn, addr):
    print(f"[SERVER] Connected by {addr}")
    conn.settimeout(10)
    try:
        while True:
            data = conn.recv(1024)
            if not data:
                break

            command = data.decode().strip().lower()
            print(f"[SERVER] Received command: {command}")

            if command == "scan":
                widths = [5, 10, 15]  # cm
                for angle in range(0, 181, 5):
                    dist = random.uniform(0.5, 2.5)  # meters
                    base_width = random.choice(widths)
                    actual_width = base_width + random.uniform(-2, 2)  # ±2 cm variation
                    message = f"ANGLE {angle} DIST {dist:.2f} WIDTH {actual_width:.1f}\n"
                    conn.sendall(message.encode())
                    time.sleep(0.05)

                conn.sendall(b"END\n")
                print("[SERVER] Scan sent")

            elif command == "quit":
                print("[SERVER] Quit command received.")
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
            threading.Thread(target=handle_client, args=(conn, addr)).start()

if __name__ == "__main__":
    start_server()
