# Seed Counter Gateway

A wireless seed counting system using Heltec ESP32 boards with LoRa communication. The system consists of a gateway device that counts seeds using optical sensors and a receiver device that displays the count on an OLED screen.

## Hardware Requirements

### Gateway Device
- Heltec ESP32 V4 (or compatible)
- 5 optical sensors (S1-S5) connected to ADC pins 2, 3, 4, 5, 6
- LoRa antenna

### Receiver Device
- Heltec ESP32 V3/V3.2 (or compatible)
- OLED display
- LoRa antenna

## Software Requirements

- Arduino IDE or PlatformIO
- Heltec Unofficial Library (for Heltec board support)
- RadioLib Library (for LoRa communication)

## Installation

1. Install the required libraries:
   - [Heltec Unofficial](https://github.com/Heltec-Aaron-Lee/WiFi_Kit_series)
   - [RadioLib](https://github.com/jgromes/Radiolib)

2. Open the appropriate `.ino` file in Arduino IDE:
   - `seed_counter_gateway.ino` for the counting/gateway device
   - `seed_counter_receiver/seed_counter_receiver.ino` for the display/receiver device

3. Select your board:
   - Gateway: Heltec WiFi LoRa 32 (V4)
   - Receiver: Heltec WiFi LoRa 32 (V3) or V3.2

4. Upload the code to the respective devices

## Configuration

### LoRa Settings
Both devices must use matching LoRa parameters (configured in the code):
- Frequency: 916.0 MHz
- Bandwidth: 125.0 kHz
- Spreading Factor: 9
- Coding Rate: 4/5
- TX Power: 14 dBm

### Sensor Calibration
The gateway automatically calibrates on startup:
- Takes 30 samples over ~240ms
- Calculates baseline values for each sensor
- Sets thresholds based on `DROP_RATIO` (0.65) and `MIN_DROP` (60)

### Timing Parameters
- Debounce: 8ms
- Clear Hold: 40ms (re-arm delay after clearing)
- Group Lockout: 600ms (failsafe timeout)

## How It Works

### Gateway Device
1. On startup, calibrates baseline ADC values for all 5 sensors
2. Continuously monitors sensor readings
3. Detects when any sensor is blocked (value drops below threshold)
4. Counts each object once per event (debounced)
5. Transmits count via LoRa in format: `CNT|<count>|<millis>`
6. Re-arms after all sensors are clear for 40ms

### Receiver Device
1. Initializes OLED display and LoRa receiver
2. Listens for LoRa packets from the gateway
3. Parses count messages and updates display
4. Shows:
   - Title: "TreeTrack"
   - Count: Current seed count (or "--" if no data)
   - Subtitle: "Counted seeds"

## Wiring

### Gateway (Heltec V4)
- Sensor S1 → ADC Pin 2
- Sensor S2 → ADC Pin 3
- Sensor S3 → ADC Pin 4
- Sensor S4 → ADC Pin 5
- Sensor S5 → ADC Pin 6
- ADC Control → Pin 37 (enables ADC block)

### Receiver (Heltec V3/V3.2)
- Vext Control → Pin 36 (enables OLED power, LOW = ON)
- OLED and LoRa are handled by the Heltec library

## Serial Monitor

Both devices output debug information via Serial at 115200 baud:
- Gateway: Shows calibration values, events, and transmission status
- Receiver: Shows received packets and parsed count values

## Troubleshooting

### Gateway Issues
- **No counts detected**: Check sensor wiring and ensure objects are blocking the sensors
- **False triggers**: Adjust `DROP_RATIO` or `MIN_DROP` values in code
- **LoRa TX failed**: Check antenna connection and LoRa settings match receiver

### Receiver Issues
- **No display**: Ensure Vext pin (36) is set LOW to power OLED
- **No packets received**: Verify LoRa settings match gateway, check antenna
- **Display shows "--"**: No valid count packets received yet

## License

This project is provided as-is for educational and agricultural use.

## Author

Seed counting system for tree seed tracking and monitoring.

