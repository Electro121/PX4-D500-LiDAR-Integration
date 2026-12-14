# Hardware reference

Reference images and the key facts used in this project. Every number here has a source listed next to it.

## Waveshare D500 LiDAR Kit

| Sensor | Dimensions (mm) |
|---|---|
| ![D500](images/waveshare-d500-lidar.png) | ![D500 dimensions](images/waveshare-d500-dimensions.png) |

Source: [Waveshare D500 LiDAR Kit wiki](https://www.waveshare.com/wiki/D500_LiDAR_Kit). The sketch's header calls it the "LDROBOT D500".

| Item | Value |
|---|---|
| Connector | 4-pin ZH 1.5 mm |
| Pin 1 Tx | Data out, 3.3 V typical (3.5 V max) |
| Pin 2 PWM | Motor speed input. Unconnected = internal 10 Hz control |
| Pin 3 GND | 0 V |
| Pin 4 P5V | 5 V typical (4.5–5.5 V) |
| Current / power | about 290 mA / 1.45 W |
| Serial | 230400 baud, 8 data bits, 1 stop bit, no parity, transmit only |
| Range | 0.03–12 m |
| Sample rate | 5000 per second |
| Scan rate | 10 Hz, 360° |
| Angular resolution | ≤ 0.72° |
| Angle direction | Clockwise, 0° = the sensor's front |
| Size | 54.00 × 46.29 mm footprint, 34.80 mm tall (drawing above) |

## ESP32 DevKit V1

![ESP32 DevKit V1](images/esp32-devkit-v1-pinout.png)

| Item | Value |
|---|---|
| Module | ESP-WROOM-32 |
| USB-serial chip | CP2102 |
| 3.3 V regulator | AMS1117-3.3 |
| Pins used | GPIO16 (RX2) ← LiDAR, GPIO18 (D18) ← Pixhawk TX, GPIO19 (D19) → Pixhawk RX, VIN, GND |

(Chip markings are read from the board image. Pin use is from `d500_px4_bridge.ino`.)

## Holybro Pixhawk 6C

| Ports | Kit contents |
|---|---|
| ![Pixhawk 6C ports](images/pixhawk-6c-ports.png) | ![Pixhawk 6C kit](images/pixhawk-6c-kit.png) |

TELEM port pinout, from the [Holybro Pixhawk 6C pinout](https://docs.holybro.com/autopilot/pixhawk-6c/pixhawk-6c-pinout). TELEM1, TELEM2 and TELEM3 all follow this for pins 1, 2, 3 and 6:

| Pin | Signal | Level | Used here |
|---|---|---|---|
| 1 | VCC | +5 V | No |
| 2 | TX (out) | 3.3 V | Optional → ESP32 GPIO18 |
| 3 | RX (in) | 3.3 V | Yes ← ESP32 GPIO19 |
| 4 | CTS (TELEM1/2) | 3.3 V | No |
| 5 | RTS (TELEM1/2) | 3.3 V | No |
| 6 | GND | – | Yes, common ground |

Holybro notes that on some TELEM3 units, pins 4 and 5 are an I2C bus instead. That doesn't affect this project, since those pins aren't used.

## Image credits

These are third-party product images supplied with the project, kept here for reference only. They belong to their owners: Waveshare (D500), Holybro (Pixhawk 6C), and the DevKit V1 pinout drawing.
