# Firmware explained

A walk through [`firmware/d500_px4_bridge/d500_px4_bridge.ino`](../firmware/d500_px4_bridge/d500_px4_bridge.ino), top to bottom. Nothing in the file has been changed for this repository. This page only explains it.

## The big picture

The ESP32 does three things over and over:

1. Read LiDAR bytes and put together complete, checked packets.
2. Drop each measured point into one of 72 direction "buckets" and keep the closest one.
3. When the LiDAR finishes a full turn, send the 72 buckets to PX4 and empty them.

Around that, it keeps PX4 informed: a heartbeat every second, and an "I don't know anything" message if the LiDAR goes quiet.

## Libraries

```cpp
#include <Arduino.h>
#include "c_library_v2/common/mavlink.h"
```

`mavlink.h` from the `common` message set gives the sketch the `mavlink_msg_*_pack()` functions and constants like `MAV_FRAME_BODY_FRD`. Because the path is relative, the `c_library_v2` folder has to sit right next to the `.ino` file. It does in this repo.

## Configuration block

| Name | Value | Meaning |
|---|---|---|
| `LIDAR_RX_PIN` | 16 | ESP32 pin for LiDAR data |
| `LIDAR_BAUD` | 230400 | D500 serial speed |
| `PIX_RX_PIN`, `PIX_TX_PIN` | 18, 19 | ESP32 pins for the Pixhawk link |
| `PIX_BAUD` | 115200 | Pixhawk link speed. Must match PX4's `SER_TELx_BAUD` |
| `MOUNT_OFFSET_DEG` | 0.0 | Angle of the LiDAR's zero mark from the nose, clockwise from above |
| `FLIP_DIRECTION` | false | Mirror the angles if left/right are swapped |
| `MIN_RANGE_CM`, `MAX_RANGE_CM` | 20, 1200 | Trusted range. Outside it = "nothing there" |
| `STALE_MS` | 500 | No full scan for this long → report "unknown" everywhere |
| `MAV_SYS` | 1 | MAVLink system ID. Must match PX4's `MAV_SYS_ID` |
| `MAV_COMP` | `MAV_COMP_ID_ONBOARD_COMPUTER` | MAVLink component ID (191) |

## Serial ports

```cpp
HardwareSerial &lidar = Serial2;
HardwareSerial &pix = Serial1;
```

The ESP32 has three hardware UARTs. `Serial` (UART0) is the USB debug port. `Serial2` is used for the LiDAR and `Serial1` for the Pixhawk. Both are moved to the pins in the config block when `begin()` is called in `setup()`.

## Data kept in memory

| Variable | What it holds |
|---|---|
| `slotMin[72]` | Closest valid distance (cm) seen in each 5° slot during this turn. Starts at `0xFFFF` |
| `slotSeen[72]` | Whether *any* point landed in the slot this turn, valid or not |
| `lastOut[72]` | The last array sent to PX4. Used for the debug print |
| `pkt[47]`, `pktIdx` | The packet being assembled, and how many bytes it has so far |
| `lastStart`, `haveLast` | Start angle of the previous packet, for spotting a new revolution |
| `okCount`, `crcErr`, `scanCount` | Counters for the debug line |
| `lastScanMs`, `lastHbMs`, `lastStaleMs`, `lastDbgMs` | Timestamps for the periodic jobs |

## Functions

### `crc8()`

Checks a D500 packet. It's a standard 8-bit CRC with polynomial `0x4D`, starting value 0 and no bit reversal. The sketch runs it over the first 46 bytes and compares the result with byte 46.

### `resetBins()`

Sets every slot back to "not seen, no reading" before a new revolution.

### `feed(b)` – finding packets in the byte stream

Serial data is just a stream of bytes, so the code needs a way to find where each packet starts:

- With no bytes collected, it waits for `0x54`.
- With one byte collected, it needs `0x2C`. If it gets something else it starts over (and if that something else is `0x54`, it treats it as a new start).
- After that it collects bytes until it has 47, then checks the CRC. Good packets go to `handlePacket()` and bump `okCount`. Bad ones bump `crcErr` and are dropped.

### `handlePacket()` – one packet, twelve points

- Reads the start angle (bytes 4–5) and end angle (bytes 42–43). Both are in hundredths of a degree, so `9000` means 90.00°.
- **New-turn detection:** within one revolution the start angle only goes up. If this packet's start angle is *lower* than the previous one, the LiDAR has passed 0°, so `publishScan()` runs first to send the finished turn.
- Works out the angular span (adding 36000 if the packet crosses 0°).
- Spreads the 12 points evenly: point `i` is at `start + span × i / 11`. Each distance (2 bytes, millimetres) goes to `addPoint()`. The intensity byte isn't used.

### `addPoint(angle, mm)` – which slot?

1. If `FLIP_DIRECTION` is set, the angle becomes `360 − angle`.
2. `MOUNT_OFFSET_DEG` is added, and the result is wrapped into 0–360°.
![72 slots around the drone](figures/obstacle-sectors.svg)

3. The slot number is `(angle + 2.5) / 5`, rounded down, wrapped to 0–71. Adding half a slot first means **slot 0 is centred on the nose** (−2.5° to +2.5°), slot 18 on the right, slot 36 behind and slot 54 on the left.
4. The slot is marked as seen.
5. The distance is converted to cm. If it's 0, under `MIN_RANGE_CM` or over `MAX_RANGE_CM`, it is ignored. Otherwise it's kept if it is closer than what the slot already has.

Because the D500 measures clockwise (per the Waveshare wiki) and MAVLink's `OBSTACLE_DISTANCE` also counts clockwise, the default `FLIP_DIRECTION = false` lines up the two without any conversion.

### `publishScan()` – one full turn

For each slot:

| Slot state | Value sent | PX4 reads it as |
|---|---|---|
| No point landed here this turn | `65535` (`UINT16_MAX`) | Unknown |
| Points landed, none within 20–1200 cm | `1201` (`MAX_RANGE_CM + 1`) | Clear, no obstacle |
| At least one valid point | the closest, in cm | Obstacle at that distance |

These meanings come from the `OBSTACLE_DISTANCE` definition in `c_library_v2/common/mavlink_msg_obstacle_distance.h`.

Then it sends the message, records the time in `lastScanMs`, counts the scan and resets the bins.

### `sendObstacle(distances)`

Packs and writes one `OBSTACLE_DISTANCE` (message ID 330) to the Pixhawk port:

```
time_usec    = micros()
sensor_type  = MAV_DISTANCE_SENSOR_LASER
distances    = the 72 values
increment    = 5            (degrees per slot)
min_distance = 20, max_distance = 1200 (cm)
increment_f  = 0            (so the integer increment is used)
angle_offset = 0            (slot 0 = straight ahead)
frame        = MAV_FRAME_BODY_FRD   (relative to the drone, not north)
```

### `sendHeartbeat()`

A standard MAVLink `HEARTBEAT` with type `MAV_TYPE_ONBOARD_CONTROLLER`, autopilot `MAV_AUTOPILOT_INVALID` (meaning "I'm not a flight controller") and state `MAV_STATE_ACTIVE`.

### `setup()`

- USB serial at 115200 for debug.
- LiDAR UART receive buffer raised to 1024 bytes. At 230400 baud, about 23 kB arrive per second, and the bigger buffer gives `loop()` some slack.
- LiDAR UART opened RX-only (`TX = -1`). Pixhawk UART opened on GPIO18/19.
- Bins cleared and `lastOut` filled with "unknown".
- Prints `D500 -> PX4 bridge started`.

### `loop()`

Every pass:

1. Read every waiting LiDAR byte into `feed()`.
2. Every 1000 ms: send a heartbeat.
3. If no scan has been published for more than `STALE_MS` (500 ms): send an all-"unknown" `OBSTACLE_DISTANCE`, at most once every 100 ms. This also happens for the first half-second after power-up, before the first scan.
4. Every 1000 ms: print the debug line.

## The debug line

```
pkts ok=<good packets> crcErr=<bad packets> scans=<revolutions> | F=<slot0> R=<slot18> B=<slot36> L=<slot54>
```

The counters are totals since boot. `F/R/B/L` are copied from `lastOut`, which only changes when a real scan is published. The all-"unknown" stale messages don't change them. So if the LiDAR stops, the four values freeze and `scans` stops rising.

## Message timing summary

| Message | When |
|---|---|
| `OBSTACLE_DISTANCE` (real data) | Once per LiDAR revolution (D500 default: 10 Hz) |
| `OBSTACLE_DISTANCE` (all unknown) | Every 100 ms while no revolution has finished for 500 ms |
| `HEARTBEAT` | Every 1 s |
| USB debug line | Every 1 s |
