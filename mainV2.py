import socket
import numpy as np
import cv2
import time
import struct
from collections import deque
from micro_model2 import getPrediction

UDP_HOST = '0.0.0.0'
UDP_PORT = 8080  
ESP32_FEEDBACK_PORT = 8081 

FRAME_START_MARKER = 0xAA
FRAME_END_MARKER = 0xFF

current_frame_buffer = bytearray()
current_frame_size = 0
current_frame_width = 0
current_frame_height = 0
current_frame_counter = 0
frame_in_progress = False

latest_frame = None
latest_frame_counter = 0

processed_frames = deque(maxlen=20)

esp32_ip = None

def simulate_ai_model(image):
    return getPrediction(image)

def send_ai_result(frame_counter, result, target_ip):
    """Send the AI result (0 or 1) back to the ESP32 along with the frame counter"""
    if target_ip is None:
        print("Cannot send result: ESP32 IP address unknown")
        return
        
    try:
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)        
        
        packet = bytearray(5)
        
        packet[0] = frame_counter & 0xFF
        packet[1] = (frame_counter >> 8) & 0xFF
        packet[2] = (frame_counter >> 16) & 0xFF
        packet[3] = (frame_counter >> 24) & 0xFF
        
        packet[4] = result

        sock.sendto(packet, (target_ip, ESP32_FEEDBACK_PORT))
        
    except Exception as e:
        print(f"Error sending AI result: {e}")

def process_received_data(data):
    """Process incoming UDP data and return complete frames if available"""
    global current_frame_buffer, current_frame_size, current_frame_width
    global current_frame_height, current_frame_counter, frame_in_progress
    
    complete_frame = None
    
    if not data:
        return complete_frame
    
    if len(data) >= 13 and data[0] == FRAME_START_MARKER:
        width = struct.unpack("<H", data[1:3])[0]        
        height = struct.unpack("<H", data[3:5])[0]       
        total_size = struct.unpack("<I", data[5:9])[0]
        frame_counter = struct.unpack("<I", data[9:13])[0]  
        
        # Validate frame dimensions and size
        MAX_WIDTH = 800
        MAX_HEIGHT = 600
        MAX_FRAME_SIZE = 1000000  # 1MB max
        
        if width > MAX_WIDTH or height > MAX_HEIGHT or total_size > MAX_FRAME_SIZE or width == 0 or height == 0:
            print(f"Invalid frame header: {width}x{height}, {total_size} bytes - SKIPPING")
            return complete_frame
        
        current_frame_buffer = bytearray()
        current_frame_size = total_size
        current_frame_width = width
        current_frame_height = height
        current_frame_counter = frame_counter
        frame_in_progress = True
        
        print(f"New frame #{frame_counter}: {width}x{height}, {total_size} bytes")
        return complete_frame
        
    if len(data) == 1 and data[0] == FRAME_END_MARKER:
        if frame_in_progress and len(current_frame_buffer) == current_frame_size:
            try:
                frame_array = np.frombuffer(current_frame_buffer, dtype=np.uint8)
                frame = frame_array.reshape((current_frame_height, current_frame_width))
                complete_frame = (current_frame_counter, frame.copy())
                
            except Exception as e:
                print(f"Error processing frame: {e}")
                
        frame_in_progress = False
        return complete_frame
        
    if frame_in_progress:
        current_frame_buffer.extend(data)
        
    return complete_frame

def startServer():
    global latest_frame, latest_frame_counter, esp32_ip, processed_frames
    
    print("Received Address: ", esp32_ip)
    time.sleep(5)
    print("ESP32 Camera AI System Starting")
    print("===============================")
    print("This system receives grayscale images from an ESP32")
    print("Processes them with an AI model, and sends results back")
    print("Press 'q' on the display window to exit")
    print("===============================")
    
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind((UDP_HOST, UDP_PORT))
    sock.settimeout(0.01)
    
    frame_count = 0
    start_time = time.time()
    fps = 0
    display_start_time = time.time()
    last_display_time = display_start_time
    
    while True:
        # Receive data (non-blocking with short timeout)
        try:
            data, _ = sock.recvfrom(65535)
            complete_frame = process_received_data(data)
            
            if complete_frame is not None:
                frame_counter, frame = complete_frame
                latest_frame = frame
                latest_frame_counter = frame_counter
                processed_frames.append((frame_counter, frame))
                
        except socket.timeout:
            pass
        except Exception as e:
            print(f"Error receiving data: {e}")
        
        # Process AI on available frames
        if processed_frames:
            frame_counter, frame = processed_frames.popleft()
            ai_result = simulate_ai_model(frame)
            
            if esp32_ip is not None:
                send_ai_result(frame_counter, ai_result, esp32_ip)
        
        # Display update (throttled to avoid excessive redraws)
        current_time = time.time()
        if current_time - last_display_time >= 0.033:  # ~30 FPS display update
            last_display_time = current_time
            
            if latest_frame is not None:
                frame_count += 1
                elapsed_time = current_time - start_time
                
                if elapsed_time >= 1.0:
                    fps = frame_count / elapsed_time
                    frame_count = 0
                    start_time = current_time
                
                display_frame = cv2.cvtColor(latest_frame, cv2.COLOR_GRAY2BGR)
                ai_result = simulate_ai_model(latest_frame)
                
                h, w = latest_frame.shape
                center_y, center_x = h // 2, w // 2
                center_h, center_w = h // 4, w // 4
                cv2.rectangle(display_frame, 
                             (center_x-center_w//2, center_y-center_h//2),
                             (center_x+center_w//2, center_y+center_h//2),
                             (0, 255, 0) if ai_result == 1 else (0, 0, 255), 2)
                
                cv2.putText(display_frame, f"Frame: {latest_frame_counter}", (10, 20), 
                           cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 255, 0), 1)
                cv2.putText(display_frame, f"FPS: {fps:.1f}", (10, 40), 
                           cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 255, 0), 1)
                cv2.putText(display_frame, f"AI Result: {ai_result}", (10, 60), 
                           cv2.FONT_HERSHEY_SIMPLEX, 0.5, 
                           (0, 255, 0) if ai_result == 1 else (0, 0, 255), 1)
                cv2.putText(display_frame, "Buzzer: " + ("ON" if ai_result == 1 else "OFF"), 
                           (10, 80), cv2.FONT_HERSHEY_SIMPLEX, 0.5, 
                           (0, 255, 0) if ai_result == 1 else (0, 0, 255), 1)
                
                cv2.imshow('ESP32 Camera AI Processing', display_frame)
            
            key = cv2.waitKey(1) & 0xFF
            if key == ord('q'):
                break
    
    cv2.destroyAllWindows()
    sock.close()
    print("Exiting...")