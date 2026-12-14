# Troubleshooting

Start with the USB debug line (115200 baud). It tells you which half of the system is at fault.

```
pkts ok=<good> crcErr=<bad> scans=<turns> | F=.. R=.. B=.. L=..
```

## LiDAR → ESP32

| What you see | What it means | What to do |
|---|---|---|
| Nothing at all on the serial monitor | Wrong baud or the ESP32 isn't running | Set the monitor to 115200, press **EN** |
| `ok=0 crcErr=0`, not changing | No bytes from the LiDAR | Is it spinning? Is D500 pin 1 (Tx) on GPIO16 (**RX2**, not TX2)? Is the ground shared? |
| `ok=0`, `crcErr` rising | Bytes arrive but are garbled | Usually a missing or poor ground, a long or noisy wire, or the wrong pin |
| `ok` rising, a few `crcErr` | Normal | Occasional bad packets are thrown away harmlessly |
| `ok` rising, `scans=0` | Revolutions aren't being detected | Check the LiDAR really is turning. Revolutions are detected when the start angle wraps past 0° |
| `F/R/B/L = 65535` forever | No scan has completed since boot | As above |
| Values froze and `scans` stopped | LiDAR stopped after working | Loose connector or power. PX4 is now receiving "unknown" everywhere |
| LiDAR doesn't spin | No power | Check 5 V on D500 pin 4 and GND on pin 3. The BEC must handle about 290 mA for the LiDAR alone |

## ESP32 → Pixhawk

| What you see | What it means | What to do |
|---|---|---|
| `mavlink status` shows no traffic on the port | No data arriving | ESP32 **D19** must go to TELEM **pin 3 (RX)**. Check ground on pin 6 |
| Traffic but `listener obstacle_distance` is empty | Wrong baud or port setup | `SER_TELx_BAUD = 115200`, `MAV_x_CONFIG` = the port you used, then reboot |
| QGC: "No range data received, no movement allowed" | PX4 isn't getting obstacle messages | Same checks as above |
| Data arrives but PX4 ignores it | System ID mismatch | `MAV_SYS_ID` must be `1` (same as `MAV_SYS` in the sketch) |

## In the air

| What you see | Likely cause | What to do |
|---|---|---|
| No avoidance at all | Not in Position mode, `CP_DIST` negative, or `MPC_POS_MODE` not "Acceleration based" | See [px4-setup.md](px4-setup.md) |
| Drone refuses to move in some direction with nothing there | Those slots are "unknown" (`65535`) or are seeing the frame | Run the bench direction check. Mount the LiDAR so nothing blocks it, or raise `MIN_RANGE_CM` |
| Stops too late | `CP_DIST` too small, or speed too high for a ~10 Hz update | Increase `CP_DIST` and tune `CP_DELAY`. Fly slower |
| Avoids the wrong side | Direction or offset wrong | `FLIP_DIRECTION`, `MOUNT_OFFSET_DEG` (see [testing.md](testing.md)) |

## Uploading

| What you see | What to do |
|---|---|
| No serial port | Data-capable USB cable, CP210x driver |
| `Connecting........___` then fails | Hold **BOOT** during upload |
| `mavlink.h: No such file or directory` | Keep `c_library_v2/` next to the `.ino`, inside `firmware/d500_px4_bridge/` |
