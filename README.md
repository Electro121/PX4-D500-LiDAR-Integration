# D500 LiDAR → ESP32 → PX4 Collision Prevention

A cheap spinning LiDAR helps a PX4 drone stop before it hits a wall.

## Demo video

[![Click to watch the demo on YouTube](media/demo/demo-drone-at-wall.jpg)](https://www.youtube.com/watch?v=Vxe_acjURg4)

▶️ [Watch on YouTube](https://www.youtube.com/watch?v=Vxe_acjURg4) (local copy: [`media/demo/demo-video.mp4`](media/demo/demo-video.mp4))

The pilot works the sticks while the drone hovers in front of a fabric wall. It holds its distance instead of flying into the wall.

---

## How it works

![How it works](docs/figures/how-it-works.png)

The **D500 LiDAR** spins and measures the distance to everything around the drone. An **ESP32** reads that data, works out the closest obstacle in each direction, and sends it to the **Pixhawk 6C** as a standard MAVLink message. PX4's built-in **Collision Prevention** then stops the drone before it gets too close.

All the code is one Arduino sketch: [`firmware/d500_px4_bridge/d500_px4_bridge.ino`](firmware/d500_px4_bridge/d500_px4_bridge.ino).

---

## What you need

<table>
<tr>
<td align="center" width="25%"><img src="hardware/images/waveshare-d500-lidar.png" height="150"><br><b>Waveshare D500 LiDAR</b><br>5 V, 230400 baud</td>
<td align="center" width="25%"><img src="hardware/images/esp32-devkit-v1-pinout.png" height="150"><br><b>ESP32 DevKit V1</b><br>runs the bridge code</td>
<td align="center" width="25%"><img src="hardware/images/pixhawk-6c-ports.png" height="150"><br><b>Pixhawk 6C</b><br>running PX4</td>
<td align="center" width="25%">🔋<br><b>5 V BEC</b><br>powers the LiDAR and the ESP32</td>
</tr>
</table>

You'll also need jumper wires, the D500's 4-pin cable, one 6-pin Pixhawk TELEM cable and a USB cable for the ESP32.

---

## Wiring

![Wiring diagram](docs/figures/wiring-diagram.png)

| Wire | From | To |
|---|---|---|
| 🟢 LiDAR data | D500 pin 1 **Tx** | ESP32 **RX2** (GPIO16) |
| 🔵 MAVLink | ESP32 **D19** (GPIO19) | Pixhawk TELEM2 pin 3 **RX** |
| 🟠 optional | Pixhawk TELEM2 pin 2 **TX** | ESP32 **D18** (GPIO18) |
| 🔴 5 V | BEC +5 V | D500 pin 4 and ESP32 **VIN** |
| ⚫ Ground | BEC GND | D500 pin 3, ESP32 GND and TELEM2 pin 6 |

Leave the D500 **PWM** pin and the Pixhawk's TELEM **+5 V** pin unconnected.

> The code doesn't say which TELEM port to use. TELEM1, TELEM2 and TELEM3 use the same pins, so the wiring is identical. Just set PX4 to whichever port you plug into.

Step-by-step assembly: [docs/hardware-connections.md](docs/hardware-connections.md)

---

## Quick start

**1. Upload the code**

- Install the Arduino IDE and the **esp32 by Espressif** board package.
- Open `firmware/d500_px4_bridge/d500_px4_bridge.ino`.
- Select the board **ESP32 Dev Module** and click **Upload**.

**2. Set up PX4** (QGroundControl → Parameters)

| Parameter | Value |
|---|---|
| `MAV_1_CONFIG` | `TELEM 2` |
| `SER_TEL2_BAUD` | `115200` |
| `MAV_SYS_ID` | `1` |
| `CP_DIST` | stopping distance in metres (any positive number turns it on) |
| `MPC_POS_MODE` | `Acceleration based` |

Reboot the Pixhawk afterwards.

**3. Check it on the bench** (props off). Open the Serial Monitor at 115200. You should see a line like this every second:

```
pkts ok=4521 crcErr=0 scans=97 | F=143 R=1201 B=65535 L=88
```

`F`, `R`, `B` and `L` are the distances in cm to the front, right, back and left. `1201` means clear and `65535` means no data. Hold a box in front of the drone and `F` should drop.

**4. Fly** in **Position** mode. Collision Prevention only works in that mode.

More detail: [build and upload](docs/build-and-upload.md) · [PX4 setup](docs/px4-setup.md) · [testing](docs/testing.md)

---

## Settings you might change

These are at the top of the sketch:

| Setting | Default | Change it if… |
|---|---|---|
| `MOUNT_OFFSET_DEG` | `0.0` | the LiDAR's front isn't pointing at the drone's nose |
| `FLIP_DIRECTION` | `false` | left and right come out swapped |
| `MIN_RANGE_CM` | `20` | the LiDAR is seeing the drone's own arms or props |
| `PIX_BAUD` | `115200` | you want a different baud. It must match `SER_TELx_BAUD` |

---

## Something not working?

| Problem | Check |
|---|---|
| `ok=0` | D500 Tx goes to **RX2**, the LiDAR is spinning, the grounds are joined |
| `crcErr` keeps rising | the ground wire and wire length |
| PX4 sees nothing | D19 goes to the **RX** pin (pin 3), the baud is 115200, `MAV_1_CONFIG` points at the right port |
| Drone ignores the walls | you're in Position mode and `CP_DIST` is positive |
| Upload stuck at "Connecting…" | hold the **BOOT** button |

Full list: [docs/troubleshooting.md](docs/troubleshooting.md)

---

## Learn more

| Doc | What's in it |
|---|---|
| [How the firmware works](docs/firmware-explained.md) | Each part of the code explained in plain words |
| [Hardware connections](docs/hardware-connections.md) | Pin sources, assembly steps, common mistakes |
| [Build and upload](docs/build-and-upload.md) | Arduino IDE and arduino-cli steps |
| [PX4 setup](docs/px4-setup.md) | All parameters and how to check PX4 is getting data |
| [Testing](docs/testing.md) | Bench, PX4 and flight tests |
| [Hardware reference](hardware/README.md) | Specs and pinouts for each board |
| [Host test](tools/host_test/README.md) | Runs the sketch on a PC with fake LiDAR data |

## Folders

```
firmware/d500_px4_bridge/   the Arduino sketch + MAVLink library (unchanged original code)
docs/                       guides and figures
hardware/                   board photos and specs
media/demo/                 demo video and stills
tools/host_test/            PC test for the sketch
```

## Credits

MAVLink headers come from [mavlink/c_library_v2](https://github.com/mavlink/c_library_v2) (MIT licence). The board images belong to Waveshare, Holybro and the DevKit pinout's author. No licence has been chosen for this project's own code yet.
