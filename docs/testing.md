# Testing

Work through these in order. Keep the **propellers off** until stage 4.

## Stage 0 – logic test on a PC (no hardware)

```bash
g++ -std=gnu++17 -I tools/host_test tools/host_test/host_test.cpp -o host_test
./host_test
```

All eight checks should say `PASS`. See [`../tools/host_test/README.md`](../tools/host_test/README.md).

## Stage 1 – LiDAR on its own (optional)

The Waveshare kit includes a USB adapter board (CP2102). Plug the LiDAR into a PC through it and use Waveshare's desktop software (device **LDS19**) to confirm the sensor works before involving the ESP32. This is from the Waveshare wiki, not part of this project's code.

## Stage 2 – ESP32 + LiDAR on the bench

Power the LiDAR and ESP32 as in the wiring diagram. Connect the ESP32 to your computer and open the serial monitor at 115200.

| Check | Expected |
|---|---|
| Startup line | `D500 -> PX4 bridge started` |
| `ok` | Rising by roughly 450 per second (the D500 makes 5000 measurements/s at 12 per packet). This rate is worked out from the wiki specs, not measured |
| `crcErr` | 0, or very occasionally a few |
| `scans` | Rising by about 10 per second |
| `F/R/B/L` in an open room | `1201` (clear) or real distances to the walls |

### Direction check

1. Put a box about 50 cm directly in front of the drone's nose. `F` should read about `50`.
2. Move it to the right side. `R` should read about `50`.
3. Move it to the left. `L` should read about `50`.
4. If right and left are swapped: `FLIP_DIRECTION = true`.
5. If everything is shifted by the same angle (for example, the front box shows up on the right): set `MOUNT_OFFSET_DEG` to the angle of the LiDAR's zero mark from the nose, measured clockwise from above (90 in that example).
6. Make sure the drone's own arms don't show up. With nothing around, slots at the arm angles should read `1201`, not a small number. If they don't, mount the LiDAR higher or raise `MIN_RANGE_CM`.

### Unplug test

Pull the LiDAR's Tx wire. `ok` and `scans` should stop rising. The ESP32 then sends all-"unknown" messages to PX4 every 100 ms. Note that the `F/R/B/L` numbers stay at their last values, because they only update on real scans.

## Stage 3 – ESP32 + Pixhawk on the bench

Set up PX4 as in [px4-setup.md](px4-setup.md). Then in the MAVLink Console:

- `mavlink status`: your TELEM instance should show incoming data.
- `listener obstacle_distance`: should show the distances. Walk around the drone and watch them change.
- Unplug the LiDAR. The values should all become 65535 within about half a second.

## Stage 4 – flight test

- Open area, one clear obstacle (a wall or large soft screen, as in the demo video), plenty of space behind the drone.
- Take off in Position mode, a safe distance from the obstacle.
- Fly **slowly** toward it. The drone should slow down and stop about `CP_DIST` from it.
- Try the other sides. Be ready to switch to a manual mode.

## Demo video

[YouTube](https://www.youtube.com/watch?v=Vxe_acjURg4) · local copy: [`../media/demo/demo-video.mp4`](../media/demo/demo-video.mp4)

The ~9-second outdoor clip switches between the pilot's hands on the transmitter and a multirotor hovering in front of a white fabric wall. While the pilot works the sticks, the drone stays a short distance from the wall instead of flying into it. The clip doesn't show the flight mode, parameters, telemetry or exact stick direction, so treat it as a demonstration of the behaviour, not a measurement.
