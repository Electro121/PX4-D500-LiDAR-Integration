# PX4 D500 LiDAR Collision Prevention

An ESP32-based bridge that connects the Waveshare D500 LiDAR to a Pixhawk 6C running PX4. It allows PX4 to use LiDAR distance measurements for onboard collision prevention.

## Demonstration

[![Watch the demonstration](media/demo/demo-drone-at-wall.jpg)](https://www.youtube.com/watch?v=Vxe_acjURg4)

[Watch the demonstration on YouTube](https://www.youtube.com/watch?v=Vxe_acjURg4)

The video shows the drone hovering in front of a fabric wall while the pilot controls it using the RC transmitter. As the drone approaches the wall, PX4 Collision Prevention limits its movement to maintain a safe distance.

A local copy of the video is available at `media/demo/demo-video.mp4`.

---

## How it works

![System overview](docs/figures/how-it-works.png)

The system uses three main components:

- **Waveshare D500 LiDAR:** Scans the surroundings and measures obstacle distances.
- **ESP32 DevKit V1:** Receives LiDAR data, processes the measurements, and forwards them to the flight controller.
- **Pixhawk 6C:** Receives the distance information through MAVLink and passes it to PX4's built-in Collision Prevention feature.

The ESP32 converts the LiDAR measurements into MAVLink distance sensor messages. PX4 then uses this information to limit movement towards nearby obstacles.

The bridge firmware is written as an Arduino sketch:

`firmware/d500_px4_bridge/d500_px4_bridge.ino`

---

## Hardware

The project uses the following components:

| Component | Purpose |
|---|---|
| Waveshare D500 LiDAR | Measures surrounding obstacle distances |
| ESP32 DevKit V1 | Processes and forwards LiDAR data |
| Pixhawk 6C | Runs PX4 and handles collision prevention |
| 5 V BEC | Supplies power to the LiDAR and ESP32 |

Additional items:
- D500 4-pin cable
- Pixhawk 6-pin TELEM cable
- Jumper wires
- USB cable for ESP32 programming

---

## Hardware connections

![Hardware wiring diagram](docs/figures/wiring-diagram.png)

The ESP32 acts as the communication bridge between the LiDAR and Pixhawk.

| Signal | From | To |
|---|---|---|
| LiDAR UART TX | D500 pin 1 (TX) | ESP32 RX2 (GPIO16) |
| MAVLink UART TX | ESP32 GPIO19 | Pixhawk TELEM2 pin 3 (RX) |
| MAVLink UART RX (optional) | Pixhawk TELEM2 pin 2 (TX) | ESP32 GPIO18 |
| 5 V power | BEC +5 V | D500 pin 4 and ESP32 VIN |
| Ground | BEC GND | D500 pin 3, ESP32 GND and TELEM2 pin 6 |

Leave the D500 PWM pin and Pixhawk TELEM +5 V pin disconnected.

The firmware does not require a specific TELEM port. The wiring shown uses TELEM2, but another supported TELEM port can be used with the corresponding PX4 serial-port configuration.

For detailed wiring instructions, see [Hardware Connections](docs/hardware-connections.md).

---

## Firmware setup

### Requirements

- Arduino IDE
- ESP32 board package by Espressif
- ESP32 DevKit V1
- Waveshare D500 LiDAR
- Pixhawk 6C running PX4

### Uploading the firmware

1. Install the Arduino IDE.
2. Install the ESP32 board package from Espressif.
3. Open the following sketch:

   `firmware/d500_px4_bridge/d500_px4_bridge.ino`

4. Select **ESP32 Dev Module** as the target board.
5. Connect the ESP32 through USB.
6. Compile and upload the firmware.

For additional details, see [Build and Upload](docs/build-and-upload.md).

---

## PX4 configuration

Open QGroundControl and configure the relevant PX4 parameters.

The following example uses TELEM2:

| Parameter | Value |
|---|---|
| `MAV_1_CONFIG` | TELEM 2 |
| `SER_TEL2_BAUD` | 115200 |
| `MAV_SYS_ID` | 1 |
| `CP_DIST` | Set to a positive stopping distance in metres |
| `MPC_POS_MODE` | Acceleration based |

After changing the parameters, reboot the flight controller.

Make sure the selected TELEM port and baud rate match the physical connection and ESP32 firmware configuration.

For a complete explanation of these parameters, see [PX4 Setup](docs/px4-setup.md).

---

## Checking the system

Before connecting propellers or attempting a flight, check the communication on the bench.

Open the Arduino Serial Monitor and set the baud rate to **115200**.

A typical output looks like this:

```text
pkts ok=4521 crcErr=0 scans=97 | F=143 R=1201 B=65535 L=88
```

The output provides a quick overview of the incoming LiDAR data:

| Field | Description |
|---|---|
| `pkts` | Number of successfully received packets |
| `crcErr` | Number of packet CRC errors |
| `scans` | Number of completed scans |
| `F` | Front distance (cm) |
| `R` | Right distance (cm) |
| `B` | Back distance (cm) |
| `L` | Left distance (cm) |

A reading of `1201` indicates clear space, while `65535` indicates that no valid distance measurement is available.

You can place an object in front of the LiDAR and check whether the corresponding distance reading changes.

Additional testing instructions are available in [Testing](docs/testing.md).

---

## Firmware configuration

Some settings can be adjusted directly at the beginning of the Arduino sketch.

| Setting | Default | Description |
|---|---|---|
| `MOUNT_OFFSET_DEG` | `0.0` | Adjusts the LiDAR's mounting orientation |
| `FLIP_DIRECTION` | `false` | Reverses the direction mapping if left and right are swapped |
| `MIN_RANGE_CM` | `20` | Minimum accepted measurement distance |
| `PIX_BAUD` | `115200` | UART baud rate used for Pixhawk communication |

The Pixhawk serial baud rate must match the `PIX_BAUD` setting.

---

## Troubleshooting

| Problem | Things to check |
|---|---|
| `ok=0` | Check the D500 TX connection to ESP32 GPIO16, LiDAR power, and common ground. |
| CRC errors keep increasing | Check the ground connection, wiring quality, and cable length. |
| PX4 does not receive data | Check the ESP32 TX connection to the Pixhawk RX pin, baud rate, and serial-port configuration. |
| Collision Prevention does not respond | Check that PX4 is receiving valid distance measurements, Collision Prevention is configured, and the vehicle is in a supported flight mode. |
| ESP32 remains stuck at "Connecting..." during upload | Hold the ESP32 BOOT button while starting the upload. |

More troubleshooting information is available in [Troubleshooting](docs/troubleshooting.md).

---

## Project structure

```text
PX4-D500-LiDAR-Integration/
│
├── firmware/
│   └── d500_px4_bridge/
│       └── d500_px4_bridge.ino
│
├── docs/
│   ├── figures/
│   ├── build-and-upload.md
│   ├── firmware-explained.md
│   ├── hardware-connections.md
│   ├── px4-setup.md
│   ├── testing.md
│   └── troubleshooting.md
│
├── hardware/
│   ├── images/
│   └── README.md
│
├── media/
│   └── demo/
│
└── tools/
    └── host_test/
```

## Additional documentation

| Document | Description |
|---|---|
| [Firmware Explanation](docs/firmware-explained.md) | Overview of the firmware and its main functions |
| [Hardware Connections](docs/hardware-connections.md) | Wiring details and hardware connections |
| [Build and Upload](docs/build-and-upload.md) | Instructions for compiling and uploading the firmware |
| [PX4 Setup](docs/px4-setup.md) | PX4 parameters and serial-port configuration |
| [Testing](docs/testing.md) | Bench testing and flight testing |
| [Hardware Reference](hardware/README.md) | Hardware specifications and pinout references |
| [Host Test](tools/host_test/README.md) | Testing the firmware on a computer using simulated LiDAR data |

Hardware reference images belong to their respective creators, including Waveshare and Holybro.

No license has currently been selected for the original project code.
