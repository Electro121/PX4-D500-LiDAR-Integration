# Build and upload the firmware

## What you need

- A computer with the **Arduino IDE 2.x** or **arduino-cli**
- The **esp32 by Espressif Systems** board package
- A **micro-USB data cable** (some cables only carry power)
- The **CP210x** USB driver, if your computer doesn't detect the board. The DevKit V1 uses a CP2102 chip.

The original project doesn't say which version of the ESP32 Arduino core was used. The sketch only uses `HardwareSerial::begin(baud, config, rxPin, txPin)`, `setRxBufferSize()` and `Serial.printf()`, which have been in the core for a long time. If a particular version gives you trouble, please write down which version works and add it here.

## Arduino IDE

1. *File → Preferences → Additional boards manager URLs*, add:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
2. *Tools → Board → Boards Manager*, search **esp32**, install **esp32 by Espressif Systems**.
3. *File → Open* → `firmware/d500_px4_bridge/d500_px4_bridge.ino`.
   Arduino needs the sketch to sit in a folder with the same name, and the `c_library_v2` folder must stay next to it. Don't move the `.ino` out of that folder.
4. *Tools → Board* → **ESP32 Dev Module** (or **DOIT ESP32 DEVKIT V1**, which is the same chip).
5. *Tools → Port* → the ESP32's port (`COMx` on Windows, `/dev/ttyUSB0` on Linux, `/dev/cu.SLAB_USBtoUART` or `/dev/cu.usbserial-*` on macOS).
6. Click **Verify**, then **Upload**.
7. *Tools → Serial Monitor*, set to **115200** baud.

## arduino-cli

From the repository root:

```bash
arduino-cli config init
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32

arduino-cli compile --fqbn esp32:esp32:esp32 firmware/d500_px4_bridge
arduino-cli upload  --fqbn esp32:esp32:esp32 -p /dev/ttyUSB0 firmware/d500_px4_bridge
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=115200
```

## What you should see

```
D500 -> PX4 bridge started
pkts ok=0 crcErr=0 scans=0 | F=65535 R=65535 B=65535 L=65535
pkts ok=452 crcErr=0 scans=10 | F=143 R=1201 B=1201 L=88
...
```

(The second and third lines are example values. The first line after boot may show zero counts if the LiDAR is still spinning up.)

## Upload problems

| Problem | Try |
|---|---|
| No port appears | Different USB cable, install the CP210x driver |
| Stuck at `Connecting........` | Hold **BOOT**, press and release **EN**, release **BOOT** when the upload starts |
| `fatal error: c_library_v2/common/mavlink.h: No such file` | The `c_library_v2` folder is missing or not next to the `.ino` |
| Upload works but nothing prints | Serial Monitor baud must be 115200. Press **EN** to restart and catch the startup line |

## Testing without hardware

See [`../tools/host_test/`](../tools/host_test/). It compiles the unchanged sketch on a PC with a fake Arduino layer and checks its output. That's a logic check only. It does not replace building with the ESP32 toolchain.
