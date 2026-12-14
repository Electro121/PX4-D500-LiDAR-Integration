# PX4 setup

How to get PX4 on the Pixhawk 6C to accept the ESP32's data and use it for Collision Prevention.

> The parameter file from the demo drone was not included with the project, and neither was the PX4 version. The settings below are what the firmware requires (baud rate, system ID) plus the standard PX4 Collision Prevention settings. Tune the distances for your own vehicle.

## 1. Pick the TELEM port

Use any free TELEM port. Wiring is the same on TELEM1/2/3 (see [hardware-connections.md](hardware-connections.md)). This guide uses **TELEM2**, which is a common choice for companion devices.

PX4 serial mapping on the Pixhawk 6C ([PX4 docs](https://docs.px4.io/main/en/flight_controller/pixhawk6c.html)):

| Port | UART | Device |
|---|---|---|
| TELEM1 | UART7 | `/dev/ttyS5` |
| TELEM2 | UART5 | `/dev/ttyS3` |
| TELEM3 | USART2 | `/dev/ttyS1` |

## 2. MAVLink on that port

In QGroundControl: *Vehicle Setup → Parameters*.

| Parameter | Value | Note |
|---|---|---|
| `MAV_1_CONFIG` | `TELEM 2` | Pick a free MAVLink instance (`MAV_0_…`, `MAV_1_…`, `MAV_2_…`) and point it at your port |
| `MAV_1_MODE` | `Onboard` | The usual mode for a companion device |
| `SER_TEL2_BAUD` | `115200 8N1` | **Must** match `PIX_BAUD` in the sketch. This parameter appears after `MAV_1_CONFIG` is set and the board reboots |
| `MAV_SYS_ID` | `1` | **Must** match `MAV_SYS` in the sketch (`1`) |

If you used TELEM1 or TELEM3, the baud parameter is `SER_TEL1_BAUD` or `SER_TEL3_BAUD`.

Reboot the Pixhawk.

## 3. Collision Prevention

From the [PX4 Collision Prevention guide](https://docs.px4.io/main/en/computer_vision/collision_prevention.html):

| Parameter | Value | What it does |
|---|---|---|
| `CP_DIST` | positive, in metres | The closest the drone may get to an obstacle. Negative = turned off. Measured from the sensor, not from the propeller tips, so allow for the size of your frame |
| `CP_DELAY` | tune | Allows for delay in the sensor data and in how fast the drone follows speed commands |
| `CP_GUIDE_ANG` | tune | How far (in degrees) PX4 may steer to the side of your stick direction to find a clear path |
| `CP_GO_NO_DATA` | `0` (default) | `0` = don't fly toward directions with no data. `1` = allow it |
| `MPC_POS_MODE` | `Acceleration based` | Collision Prevention only works with this Position-mode style |

Start with a large `CP_DIST` and slow speeds. Shrink it once you trust the setup.

## 4. How PX4 uses the data

- Collision Prevention only acts in **Position mode**.
- Directions the ESP32 marks as **unknown** (`65535`) count as having no data. With `CP_GO_NO_DATA = 0`, PX4 won't let the drone move that way.
- If no range data arrives for more than 0.5 s, PX4 warns *"No range data received, no movement allowed"* and stops horizontal movement. After 5 s it switches to Hold. The ESP32 keeps sending messages even when the LiDAR is dead, but they're all "unknown", so the drone still won't move toward those directions.

## 5. Check it's working

**From the PX4 side** (QGroundControl → *Analyze Tools → MAVLink Console*):

```
mavlink status
```

There should be an instance on your TELEM port with a non-zero receive rate.

```
listener obstacle_distance
```

This should print the 72 distances, updating about 10 times a second.

**From QGroundControl's MAVLink Inspector:** the ESP32's messages are only visible there if PX4 forwards them to the ground station (`MAV_1_FORWARD = 1`). That's optional and only for debugging.
