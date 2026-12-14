# Host test

Runs the real firmware sketch on an ordinary computer, with no ESP32, LiDAR or Pixhawk.

## How it works

- `Arduino.h` here is a tiny fake. It provides `millis()`, `micros()` and a `HardwareSerial` whose input and output are just byte arrays in memory.
- `host_test.cpp` does `#include "../../firmware/d500_px4_bridge/d500_px4_bridge.ino"`, so it tests the **exact** file in the firmware folder. Nothing is copied or changed.
- It builds two full revolutions of fake D500 packets (everything 5 m away, plus a 1 m object about 90° to the right), feeds them in, runs `loop()`, then decodes the MAVLink bytes the sketch wrote with the bundled MAVLink library.

## Run it

From the repository root:

```bash
g++ -std=gnu++17 -I tools/host_test tools/host_test/host_test.cpp -o host_test
./host_test
```

Expected output:

```
D500 -> PX4 bridge started
pkts ok=91 crcErr=0 scans=2 | F=500 R=100 B=500 L=500
heartbeats=1 obstacle_distance=3
first scan: F=500 R(17,18,19)=500,100,100 B=500 L=500
[PASS] all 91 packets pass CRC
[PASS] two revolutions published
[PASS] one HEARTBEAT after 1 s
[PASS] OBSTACLE_DISTANCE messages sent
[PASS] body frame, 5 deg sectors
[PASS] min/max range 20..1200 cm
[PASS] front and back read 500 cm
[PASS] object at ~90 deg lands in slots 18/19 at 100 cm
```

The program exits with code 0 if every check passes.

There are 3 `OBSTACLE_DISTANCE` messages: two real scans, plus one all-"unknown" message. The third one appears because the fake clock jumps from 100 ms to 1001 ms with no new scan in between, which is longer than `STALE_MS` (500 ms). That is the watchdog working as designed.

## Limits

This checks the parsing, binning and MAVLink packing logic. It doesn't use the ESP32 compiler, real UART timing or real LiDAR data, so it is not a replacement for a hardware test.
