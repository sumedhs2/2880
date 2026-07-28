import socket
import threading
import time
import random

# Settings
HOST = '0.0.0.0'  # Listen on all interfaces
PORT = 288        # Port your GUI expects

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
                # Simulate 0 to 180 degrees scan
                for angle in range(0, 181, 5):  # Every 5 degrees
                    # Simulate a distance between 0.5m and 2.5m
                    dist = random.uniform(0.5, 2.5)
                    # Simulate a width (5, 10, or 15 cm ±2 cm)
                    width = random.choice([5, 10, 15]) + random.uniform(-2, 2)
                    message = f"ANGLE {angle} DIST {dist:.2f} WIDTH {width:.2f}\n"
                    conn.sendall(message.encode())
                    time.sleep(0.05)  # Tiny delay between points for realism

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

