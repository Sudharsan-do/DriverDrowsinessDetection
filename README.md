# Driver Drowsiness Detection System

A real-time embedded + AI safety project that detects driver drowsiness from eye behavior and triggers an immediate buzzer alert on an ESP32-CAM edge device.

This repository demonstrates end-to-end engineering across:
- Embedded systems (ESP32-CAM firmware)
- Computer vision and AI inference (Python + dlib)
- Network protocol design (custom UDP frame transport)
- Real-time feedback control (host-to-device alert loop)

## Why This Project Stands Out

- Real-time loop from image capture to physical alert actuation
- Custom lightweight UDP protocol (frame markers, chunking, counters)
- Vision model with temporal state logic (sleep/drowsy/active counters)
- Hardware/software co-design with explicit pin-level integration
- Clear path to production improvements (security, deployment, calibration)

## System Flowchart

![System Flowchart](docs/flowchart.svg)

## Circuit Design (From Firmware)

![Circuit Design](docs/circuit-design.svg)

## Architecture Overview

1. ESP32-CAM captures grayscale QVGA frames.
2. Firmware packetizes each frame with:
   - Start marker `0xAA`
   - Width, height, payload size, frame counter
   - Chunked payload (1400-byte UDP packets)
   - End marker `0xFF`
3. Python host receives and reconstructs frames on UDP `:8080`.
4. `dlib` + 68-point landmarks estimate eye closure behavior.
5. AI status is sent back to ESP32 via UDP `:8081` using a 5-byte packet.
6. ESP32 toggles buzzer on alert status.

## AI Inference Logic

`micro_model2.py` classifies each frame into one of four states:
- `1`: Sleeping
- `2`: Drowsy
- `3`: Active
- `4`: Unknown

Current firmware alarm behavior:
- Buzzer ON when `aiResult == 1`
- Buzzer OFF otherwise

## Tech Stack

- Python 3.10+ (host)
- OpenCV (`cv2`)
- NumPy
- dlib + imutils
- Flask (ESP32 IP handoff endpoint)
- ESP32 Arduino framework (`WiFi`, `esp_camera`, `WiFiUDP`, `HTTPClient`)

## Repository Structure

- `app.py` - Flask endpoint that receives ESP32 IP and starts the pipeline
- `mainV2.py` - optimized single-loop UDP receive/infer/display pipeline
- `main.py` - threaded variant of the same processing server
- `micro_model2.py` - face/eye landmark inference and drowsiness state logic
- `arduino.ino` - ESP32-CAM firmware (streaming + feedback + buzzer)
- `shape_predictor_68_face_landmarks.dat` - landmark model file
- `docs/flowchart.svg` - generated runtime flow diagram
- `docs/circuit-design.svg` - generated hardware wiring diagram

## Quick Start

### 1) Python host setup

Install dependencies:

```bash
pip install numpy opencv-python imutils flask
```

Install dlib (choose the wheel matching your Python version from `Dlib/`):

```bash
# Example for Python 3.10 on Windows
pip install Dlib/dlib-19.22.99-cp310-cp310-win_amd64.whl
```

### 2) Start host service

```bash
python app.py
```

### 3) Flash ESP32 firmware

- Open `arduino.ino`
- Update:
  - `ssid`
  - `password`
  - `serverIP` (IP of the host running `app.py`)
- Upload to ESP32-CAM

Once connected, the ESP32 sends its local IP to Flask (`http://<serverIP>:5000/<esp32_ip>`), then begins streaming frames.

## Recruiter Demo Script (2 Minutes)

1. Start Python host and show live frame + status overlay.
2. Power ESP32-CAM and show successful host handshake.
3. Cover/open eyes or replay test input and show changing state.
4. Trigger sleeping state and demonstrate buzzer activation.
5. Explain transport protocol and safety feedback latency path.

## Engineering Notes

- The code includes both threaded and single-loop processing styles (`main.py` and `mainV2.py`).
- Landmark model file is expected at the repository root.
- To improve reliability, calibrate eye-ratio thresholds per user/camera setup.

## Security + Production Readiness

Before deployment, move secrets and network configuration out of source code:
- Replace hardcoded WiFi credentials and server IP in `arduino.ino`.
- Add basic packet integrity checks (checksum/CRC).
- Add retry/fail-safe behavior when host is unreachable.

## Future Enhancements

- Add model quantization and edge inference directly on device
- Add event logging and alert analytics dashboard
- Add configurable alert policies (`sleep`, `drowsy`, or both)
- Add enclosure-safe automotive power design and EMI protection

## License

Add your preferred license (MIT/Apache-2.0) before public release.
