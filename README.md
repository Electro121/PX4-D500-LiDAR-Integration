# D500 LiDAR → ESP32 → PX4 Collision Prevention

A small ESP32 program that lets a PX4 drone "see" walls and other obstacles around it using a cheap 360° spinning LiDAR.

The ESP32 reads raw scan data from a **Waveshare D500 LiDAR**, turns each full spin into a simple "how far is the nearest thing in each direction" table, and sends that table to a **Pixhawk 6C** running **PX4** as a MAVLink `OBSTACLE_DISTANCE` message. PX4's built-in **Collision Prevention** feature then uses it to stop the drone before it flies into something.

![Hardware connection diagram](docs/figures/wiring-diagram.png)

---

## Contents

1. [Project overview](#1-project-overview)
2. [Project objectives](#2-project-objectives)
3. [Hardware components](#3-hardware-components)
4. [Software and development environment](#4-software-and-development-environment)
5. [System architecture](#5-system-architecture)
6. [Hardware connections](#6-hardware-connections)
7. [How the three boards talk to each other](#7-how-the-three-boards-talk-to-each-other)
8. [Firmware explanation](#8-firmware-explanation)
9. [Installation and setup](#9-installation-and-setup)
10. [Configuration and usage](#10-configuration-and-usage)
11. [Build, upload and run](#11-build-upload-and-run)
12. [Testing and demonstration](#12-testing-and-demonstration)
13. [Troubleshooting](#13-troubleshooting)
14. [Future improvements](#14-future-improvements)
15. [Repository layout](#repository-layout)
16. [Credits and licence](#credits-and-licence)

---

## 1. Project overview

PX4 already knows how to avoid obstacles in Position mode. It just needs someone to tell it where the obstacles are. That "someone" is usually a companion computer or a special sensor that speaks MAVLink.

The D500 LiDAR doesn't speak MAVLink. It just streams its own binary packets over a serial wire. So this project puts an ESP32 in the middle as a translator:

```
D500 LiDAR  --(raw scan packets, 230400 baud)-->  ESP32  --(MAVLink, 115200 baud)-->  Pixhawk 6C / PX4
```

All of the logic lives in one Arduino sketch: [`firmware/d500_px4_bridge/d500_px4_bridge.ino`](firmware/d500_px4_bridge/d500_px4_bridge.ino) (about 220 lines). The only other thing it needs is the standard MAVLink C header library, which is included in the same folder.

## 2. Project objectives

What the code is built to do:

- Read the D500's data stream and check every packet with its CRC (a checksum that catches corrupted data).
- Split the 360° view around the drone into **72 slices of 5°** each and keep the **closest** reading in each slice.
- Once per LiDAR revolution, send PX4 an `OBSTACLE_DISTANCE` message in the drone's own frame (front = 0°, angles going clockwise).
- Tell PX4 the difference between "nothing there" and "I don't know", so PX4 never trusts empty or old data.
- If the LiDAR stops sending (unplugged, broken wire, crashed), switch every direction to "unknown" within half a second.
- Send a MAVLink heartbeat once a second so PX4 sees the ESP32 as a connected device.
- Print a simple once-a-second debug line over USB for bench testing.

## 3. Hardware components

| Part | What it does here | Notes |
|---|---|---|
| **Waveshare D500 LiDAR Kit** (LDROBOT D500 sensor) | Spins and measures distance all around | 5 V, about 290 mA. UART at 230400 baud, 8N1, transmit-only. 0.03–12 m range, 10 Hz scan. Angles increase clockwise. (Source: [Waveshare wiki](https://www.waveshare.com/wiki/D500_LiDAR_Kit)) |
| **ESP32 DevKit V1** (ESP-WROOM-32) | Runs the bridge firmware | Has a CP2102 USB-to-serial chip for programming. Uses two of its hardware UARTs. |
| **Holybro Pixhawk 6C** | Flight controller running PX4 | The ESP32 plugs into one of its TELEM ports. |
| **5 V BEC** (voltage regulator) | Powers the LiDAR and the ESP32 | Called for in the code comments. Its exact model and input source are not in the project files. |
| Wires / connectors | | D500 uses a 4-pin 1.5 mm ZH connector. Pixhawk TELEM ports are 6-pin. |
| A PX4 multirotor | The vehicle | The demo video shows a multirotor. Frame details are not part of this repo. |

Reference photos and drawings are in [`hardware/`](hardware/).

## 4. Software and development environment

| Tool | Used for |
|---|---|
| **Arduino IDE** (or `arduino-cli`) | Building and uploading the `.ino` sketch |
| **Espressif "esp32" board package** for Arduino | ESP32 support (`HardwareSerial`, `setRxBufferSize`, `Serial.printf`, custom UART pins) |
| **MAVLink C library v2** (`c_library_v2`) | Packing MAVLink messages. Included in `firmware/d500_px4_bridge/c_library_v2/`, cloned from [mavlink/c_library_v2](https://github.com/mavlink/c_library_v2) at commit `a2d0ecf` (build date "Wed Oct 28 2026" in `common/version.h`). |
| **PX4 Autopilot** on the Pixhawk 6C | Collision Prevention |
| **QGroundControl** | Setting PX4 parameters and checking the data |
| CP210x USB driver | Only if your computer doesn't detect the ESP32 |

The project files do not record which Arduino-ESP32 core version or which PX4 version was used. The sketch only uses long-standing APIs, so recent versions should work, but treat this as **not yet confirmed**.

## 5. System architecture

```mermaid
flowchart LR
    L["D500 LiDAR<br/>spins at ~10 Hz<br/>47-byte packets"] -- "UART 230400<br/>D500 Tx → GPIO16" --> P

    subgraph ESP["ESP32 DevKit V1 (d500_px4_bridge.ino)"]
      P["Packet parser<br/>header 0x54 0x2C<br/>CRC8 check"] --> B["72 × 5° bins<br/>closest reading per bin"]
      B -- "one full turn done" --> M["Build OBSTACLE_DISTANCE"]
      W["Watchdog<br/>no scan for 500 ms"] --> U["All bins = unknown"]
      H["Heartbeat 1 Hz"]
    end

    M -- "UART 115200<br/>GPIO19 → TELEM RX" --> PX["Pixhawk 6C / PX4<br/>Collision Prevention"]
    U --> PX
    H --> PX
    ESP -. USB debug 115200 .-> PC["Laptop serial monitor"]
```

In plain words: bytes come in from the LiDAR, get assembled into packets, every good packet's 12 distance points get dropped into the right 5° slice, and when the LiDAR completes a turn the whole 72-slice table goes out to PX4. A watchdog and a heartbeat run alongside.

## 6. Hardware connections

Full diagram: [`docs/figures/wiring-diagram.svg`](docs/figures/wiring-diagram.svg) · step-by-step guide: [`docs/hardware-connections.md`](docs/hardware-connections.md)

**Data wires** (all 3.3 V logic, no level shifter needed):

| From | To | Why |
|---|---|---|
| D500 pin 1 **Tx** | ESP32 **GPIO16** (labelled RX2) | LiDAR data in (`LIDAR_RX_PIN 16`) |
| ESP32 **GPIO19** (D19) | Pixhawk TELEM pin 3 **RX** | MAVLink out (`PIX_TX_PIN 19`) |
| Pixhawk TELEM pin 2 **TX** | ESP32 **GPIO18** (D18) | Listed in the code (`PIX_RX_PIN 18`), but the current firmware never reads it, so this one is optional |
| D500 pin 2 **PWM** | *nothing* | Left floating, the D500 controls its own motor at 10 Hz |

**Power and ground:**

| From | To |
|---|---|
| 5 V BEC **+5 V** | D500 pin 4 **P5V** and ESP32 **VIN** |
| 5 V BEC **GND** | D500 pin 3 **GND**, ESP32 **GND** and Pixhawk TELEM pin 6 **GND** (common ground) |
| Pixhawk TELEM pin 1 (+5 V) | *not connected* |

> **Needs confirming:** the code doesn't say *which* TELEM port. TELEM1, TELEM2 and TELEM3 on the 6C use the same pin numbers for VCC/TX/RX/GND, so the wiring is the same either way. Just make sure the PX4 settings in section 9 point at the port you actually used. The BEC model and what feeds it are also not documented.

## 7. How the three boards talk to each other

There are two separate serial links and one USB link. They don't share anything except ground.

**LiDAR → ESP32 (one-way).** The D500 starts streaming as soon as it has power. There are no commands to send it. The ESP32 listens on its `Serial2` UART at 230400 baud, with only an RX pin set (TX is `-1`, meaning unused). Each packet is 47 bytes:

| Bytes | Meaning |
|---|---|
| 0–1 | Header `0x54 0x2C` |
| 2–3 | Rotation speed |
| 4–5 | Start angle, in hundredths of a degree |
| 6–41 | 12 measurements × (distance in mm, 2 bytes + intensity, 1 byte) |
| 42–43 | End angle, in hundredths of a degree |
| 44–45 | Timestamp |
| 46 | CRC8 checksum |

(This layout comes from the comments and parser in the sketch. The Waveshare wiki does not publish it.)

**ESP32 → Pixhawk (MAVLink v2).** The ESP32 uses `Serial1` at 115200 baud on GPIO18 (RX) / GPIO19 (TX). It sends two kinds of messages, both from system ID `1`, component ID `MAV_COMP_ID_ONBOARD_COMPUTER` (191):

- `HEARTBEAT`, once a second, describing itself as an onboard controller.
- `OBSTACLE_DISTANCE`, once per LiDAR revolution (about 10 times a second with the D500's default 10 Hz spin), or every 100 ms filled with "unknown" if the LiDAR has gone quiet.

Inside each `OBSTACLE_DISTANCE`:

| Field | Value sent | Meaning |
|---|---|---|
| `sensor_type` | `MAV_DISTANCE_SENSOR_LASER` | It's a laser sensor |
| `distances[72]` | cm per 5° slice | see the three special values below |
| `increment` | `5` | each slice is 5° wide, going clockwise |
| `min_distance` / `max_distance` | `20` / `1200` cm | trusted range |
| `angle_offset` | `0` | slice 0 points straight ahead |
| `frame` | `MAV_FRAME_BODY_FRD` | angles are relative to the drone's nose, not north |

The three kinds of values in `distances[]`:

- **A number from 20 to 1200** – something was seen this many centimetres away.
- **1201** (`max_distance + 1`) – the LiDAR looked in this direction and saw nothing within 12 m. "Clear."
- **65535** (`UINT16_MAX`) – no data for this direction. "Unknown."

**ESP32 → laptop (USB).** Only for bench testing. See section 12.

![72 sectors around the drone](docs/figures/obstacle-sectors.svg)

## 8. Firmware explanation

A guided walk-through of every function is in [`docs/firmware-explained.md`](docs/firmware-explained.md). The short version:

1. **`feed()`** collects bytes one at a time. It waits for `0x54`, then `0x2C`, then reads the rest of the 47-byte packet. If the header breaks halfway it starts over.
2. **`crc8()`** checks the last byte. Good packets go on, bad ones just bump the `crcErr` counter.
3. **`handlePacket()`** reads the start and end angle and spreads the 12 points evenly between them. If the start angle is *smaller* than the last one, the LiDAR has wrapped past 0°, so a full turn is finished and it calls `publishScan()` first.
4. **`addPoint()`** applies `FLIP_DIRECTION` and `MOUNT_OFFSET_DEG`, works out which of the 72 slices the point belongs in (slice 0 is centred on the nose and covers −2.5° to +2.5°), marks that slice as "seen", and keeps the reading if it's the closest so far. Readings of 0, below 20 cm or above 1200 cm are not stored, but the slice still counts as seen.
5. **`publishScan()`** turns the slices into the 72 numbers described above, sends them, and clears everything for the next turn.
6. **`loop()`** keeps feeding bytes, sends the heartbeat every second, sends "all unknown" every 100 ms when no scan has finished for 500 ms, and prints the debug line every second.

The 20 cm minimum also has a second job: it hides the drone's own arms and propellers if the LiDAR can see them.

## 9. Installation and setup

Detailed versions: [`docs/build-and-upload.md`](docs/build-and-upload.md) and [`docs/px4-setup.md`](docs/px4-setup.md).

**A. Get the code**

```bash
git clone https://github.com/<your-username>/d500-lidar-px4-collision-prevention.git
```

The MAVLink headers are already inside `firmware/d500_px4_bridge/c_library_v2/`, so there's nothing else to download.

**B. Set up Arduino for the ESP32**

1. Install the Arduino IDE.
2. In *File → Preferences → Additional boards manager URLs* add
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. In *Boards Manager*, install **esp32 by Espressif Systems**.
4. Plug in the ESP32. If no serial port shows up, install the CP210x driver.

**C. Wire it up** following section 6. Leave the propellers off for the first tests.

**D. Set up PX4** in QGroundControl (*Vehicle Setup → Parameters*). The table assumes you used **TELEM2**; change the names if you used another port.

| Parameter | Set to | Why |
|---|---|---|
| `MAV_1_CONFIG` | `TELEM 2` | Run a MAVLink instance on the port the ESP32 is plugged into |
| `MAV_1_MODE` | `Onboard` | The usual mode for a companion device |
| `SER_TEL2_BAUD` | `115200 8N1` | Must match `PIX_BAUD` in the sketch |
| `MAV_SYS_ID` | `1` | Must match `MAV_SYS` in the sketch |
| `CP_DIST` | a positive distance in metres | Turns Collision Prevention on. Negative = off |
| `MPC_POS_MODE` | `Acceleration based` | Required by Collision Prevention |
| `CP_GO_NO_DATA` | `0` (default) | Don't let the drone move toward "unknown" directions |

Reboot the Pixhawk after changing serial settings.

The real parameter values used on the demo drone were not included with the project, so pick and tune `CP_DIST` (and `CP_DELAY`, `CP_GUIDE_ANG`) for your own vehicle, starting with a generous distance.

## 10. Configuration and usage

Everything you're meant to change is in the `CONFIG` block at the top of the sketch:

| Setting | Default | What it's for |
|---|---|---|
| `LIDAR_RX_PIN` | `16` | ESP32 pin wired to D500 Tx |
| `LIDAR_BAUD` | `230400` | D500 baud rate. Don't change |
| `PIX_RX_PIN` / `PIX_TX_PIN` | `18` / `19` | ESP32 pins for the Pixhawk link |
| `PIX_BAUD` | `115200` | Must equal `SER_TELx_BAUD` in PX4 |
| `MOUNT_OFFSET_DEG` | `0.0` | How far the LiDAR's zero mark is turned from the nose, clockwise, seen from above |
| `FLIP_DIRECTION` | `false` | Set `true` if left and right come out swapped |
| `MIN_RANGE_CM` | `20` | Ignore anything closer (props, frame) |
| `MAX_RANGE_CM` | `1200` | Ignore anything farther (12 m is the D500's limit) |
| `STALE_MS` | `500` | How long without a full scan before everything is reported "unknown" |
| `MAV_SYS` | `1` | Must equal PX4's `MAV_SYS_ID` |

The code in this repository is kept exactly as it was handed over. If your LiDAR is mounted differently, change these values in your own copy.

**Using it in flight:** power up, wait until PX4 is happy, take off and switch to **Position** mode. Collision Prevention only acts in Position mode. When you push the stick toward an obstacle, PX4 slows the drone and stops it about `CP_DIST` away from it. In other modes the data is received but not used.

## 11. Build, upload and run

**Arduino IDE**

1. Open `firmware/d500_px4_bridge/d500_px4_bridge.ino`. (The folder name must match the file name, which is why it is arranged this way.)
2. *Tools → Board* → **ESP32 Dev Module** (or **DOIT ESP32 DEVKIT V1**).
3. Choose the ESP32's port and click **Upload**. If it hangs on "Connecting…", hold the **BOOT** button until the upload starts.
4. Open the Serial Monitor at **115200** baud. You should see `D500 -> PX4 bridge started`, then one status line per second.

**arduino-cli**

```bash
arduino-cli core install esp32:esp32
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/d500_px4_bridge
arduino-cli upload  --fqbn esp32:esp32:esp32 -p /dev/ttyUSB0 firmware/d500_px4_bridge
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=115200
```

(Use your own port name, for example `COM5` on Windows.)

## 12. Testing and demonstration

### Bench test (props off)

The debug line looks like this (example values):

```
pkts ok=4521 crcErr=0 scans=97 | F=143 R=1201 B=65535 L=88
```

- `ok` should climb steadily. `crcErr` should stay at or near 0.
- `scans` should go up by about 10 every second.
- `F`, `R`, `B`, `L` are the front (slot 0), right (slot 18), back (slot 36) and left (slot 54) values in cm. `1201` = clear, `65535` = no data.

Hold a box in front of the drone: `F` should drop to the box's distance. Move it to the right side: `R` should drop. If it shows up in `L` instead, set `FLIP_DIRECTION = true`. If the reading shows up in the wrong slot by a fixed angle, adjust `MOUNT_OFFSET_DEG`.

Then check PX4 is receiving the data. In QGroundControl, open *Analyze Tools → MAVLink Console* and run `listener obstacle_distance`. More checks are in [`docs/testing.md`](docs/testing.md).

### Run the firmware on a PC (no hardware)

[`tools/host_test/`](tools/host_test/) compiles the **unchanged** sketch on a normal computer with a tiny fake Arduino layer, feeds it made-up D500 packets, and decodes what it sends to the "Pixhawk":

```bash
g++ -std=gnu++17 -I tools/host_test tools/host_test/host_test.cpp -o host_test && ./host_test
```

All checks pass with the code in this repo. This proves the parsing, binning and MAVLink packing work, but it is not a substitute for testing on the real ESP32.

### Demonstration video

▶️ **[Watch on YouTube](https://www.youtube.com/watch?v=Vxe_acjURg4)** (a copy is also in [`media/demo/demo-video.mp4`](media/demo/demo-video.mp4))

| Pilot on the transmitter | Drone holding in front of the wall |
|---|---|
| ![Pilot on the transmitter](media/demo/demo-pilot-transmitter.jpg) | ![Drone holding in front of the wall](media/demo/demo-drone-at-wall.jpg) |

What you can see in the roughly 9-second clip, filmed outdoors: the camera switches back and forth between the pilot's hands on the RC transmitter and a multirotor hovering in front of a white fabric wall. While the pilot is working the sticks, the drone stays hovering a short distance from the wall and doesn't fly into it.

What the video doesn't show: the flight mode, PX4 parameters, telemetry or the actual distances. It also doesn't show exactly which way the stick is pushed. So it shows the expected behaviour, but it isn't a measured test.

## 13. Troubleshooting

More cases are in [`docs/troubleshooting.md`](docs/troubleshooting.md).

| Symptom | Likely cause | Fix |
|---|---|---|
| `ok=0` and `crcErr=0` | No bytes reaching GPIO16 | Check D500 Tx goes to GPIO16 (RX2), the LiDAR has 5 V and is spinning, and grounds are shared |
| `crcErr` climbing fast | Noisy or wrong signal | Shorter wires, solid common ground, confirm it's the Tx pin |
| `ok` climbs, `scans` stays 0 | Revolutions not detected | Shouldn't happen with a spinning D500. Check the LiDAR is really rotating |
| `F/R/B/L` all `65535` and `scans=0` | No full revolution since boot | Same as above. (These four values only change when a scan is published, so if the LiDAR dies later they freeze at their last values. Watch `scans` instead.) |
| PX4 receives nothing | TX/RX swapped, baud mismatch, or wrong `MAV_x_CONFIG` port | GPIO19 must go to TELEM **RX** (pin 3). Set `SER_TELx_BAUD` = 115200 and reboot |
| "No range data received, no movement allowed" in QGC | PX4 isn't getting `OBSTACLE_DISTANCE` | As above |
| Drone won't move in some directions | Those slices are "unknown" or blocked by the frame | Check which slots read `65535`. Raise `MIN_RANGE_CM` if the props are being detected |
| Avoidance does nothing | Not in Position mode, `CP_DIST` negative, or `MPC_POS_MODE` wrong | See section 9 |
| Left/right reversed | Sensor direction | `FLIP_DIRECTION = true` |
| Upload stuck at "Connecting…" | ESP32 not in download mode | Hold **BOOT** while uploading |

## 14. Future improvements

None of these are implemented. They are ideas for whoever picks this up next:

- Save `MOUNT_OFFSET_DEG`, `FLIP_DIRECTION` and the range limits somewhere you can change them without recompiling (for example, ESP32 flash storage, set over USB).
- Use the Pixhawk → ESP32 line that is already wired: for example, read PX4's heartbeat and only start sending once the link is confirmed.
- Use the timestamp the D500 sends instead of `micros()` at send time.
- Use the intensity value to throw away weak or doubtful points.
- Use finer slices with `increment_f`. The current 5° slices fill the 72-entry message exactly.
- Publish a mounting bracket and a measured photo of the installed sensor.
- Record a flight log with telemetry next to the video, so the stopping distance can be measured.

---

## Repository layout

```
d500-lidar-px4-collision-prevention/
├── README.md                     ← you are here
├── .gitignore
├── firmware/
│   └── d500_px4_bridge/          ← Arduino sketch folder (unchanged from the original)
│       ├── d500_px4_bridge.ino   ← the whole bridge firmware
│       └── c_library_v2/         ← MAVLink v2 C headers (mavlink/c_library_v2 @ a2d0ecf)
├── docs/
│   ├── hardware-connections.md   ← wiring tables and assembly steps
│   ├── firmware-explained.md     ← function-by-function walk-through
│   ├── build-and-upload.md       ← toolchain setup, compile, flash
│   ├── px4-setup.md              ← PX4 / QGroundControl parameters
│   ├── testing.md                ← bench, PX4 and flight checks
│   ├── troubleshooting.md
│   └── figures/
│       ├── wiring-diagram.svg / .png
│       └── obstacle-sectors.svg
├── hardware/
│   ├── README.md                 ← parts, specs and pinouts with sources
│   └── images/                   ← reference photos of the ESP32, D500 and Pixhawk 6C
├── media/
│   └── demo/                     ← demo video copy and still frames
└── tools/
    └── host_test/                ← runs the unchanged sketch on a PC with fake LiDAR data
```

**About the original files:** everything in `firmware/d500_px4_bridge/` is byte-for-byte the same as the original project. The only thing left out is the hidden `.git` folder inside `c_library_v2/`, which was the leftover from cloning the MAVLink repo. Keeping it would make GitHub treat that folder as a broken sub-repository.

## Credits and licence

- MAVLink C headers: [mavlink/c_library_v2](https://github.com/mavlink/c_library_v2), MIT licence.
- D500 specifications and pinout: [Waveshare D500 LiDAR Kit wiki](https://www.waveshare.com/wiki/D500_LiDAR_Kit).
- Pixhawk 6C pinout: [Holybro Pixhawk 6C pinout](https://docs.holybro.com/autopilot/pixhawk-6c/pixhawk-6c-pinout). Collision Prevention: [PX4 user guide](https://docs.px4.io/main/en/computer_vision/collision_prevention.html).
- The reference images in `hardware/images/` are third-party product images (Waveshare, Holybro and a DevKit V1 pinout drawing) supplied with the project. They are included for reference only and belong to their owners.

No licence has been chosen for the project's own code yet. Add a `LICENSE` file before publishing if you want others to be able to reuse it.
