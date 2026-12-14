# Hardware connections

This page explains how to wire the D500 LiDAR, the ESP32 DevKit V1 and the Pixhawk 6C together, and where each pin number comes from.

![Wiring diagram](figures/wiring-diagram.png)

Vector version: [`figures/wiring-diagram.svg`](figures/wiring-diagram.svg)

## Where the pin numbers come from

| Fact | Source |
|---|---|
| ESP32 GPIO16 = LiDAR in, GPIO18 = Pixhawk in, GPIO19 = Pixhawk out | `#define`s and the wiring comment at the top of `firmware/d500_px4_bridge/d500_px4_bridge.ino` |
| Baud rates 230400 (LiDAR) and 115200 (Pixhawk) | Same file, `LIDAR_BAUD` and `PIX_BAUD` |
| "All 3.3 V logic", "common GND", "power LiDAR + ESP32 from a 5 V BEC" | Wiring comment in the same file |
| D500 pins 1 Tx, 2 PWM, 3 GND, 4 P5V. Tx is 3.3 V typical. Supply 4.5–5.5 V, about 290 mA. PWM left floating = internal 10 Hz speed control | [Waveshare D500 LiDAR Kit wiki](https://www.waveshare.com/wiki/D500_LiDAR_Kit) |
| Pixhawk 6C TELEM pin 1 +5 V, pin 2 TX (out), pin 3 RX (in), pin 4 CTS, pin 5 RTS, pin 6 GND, all 3.3 V signals | [Holybro Pixhawk 6C pinout](https://docs.holybro.com/autopilot/pixhawk-6c/pixhawk-6c-pinout) |
| DevKit V1 labels: GPIO16 is printed "RX2", GPIO18 "D18", GPIO19 "D19", 5 V input "VIN" | Board pinout image in [`../hardware/images/esp32-devkit-v1-pinout.png`](../hardware/images/esp32-devkit-v1-pinout.png) |

## Connection table

### Data (UART)

| # | From | To | Direction | Used by firmware? |
|---|---|---|---|---|
| 1 | D500 pin 1 **Tx** | ESP32 **GPIO16 / RX2** | LiDAR → ESP32 | Yes: `Serial2` RX at 230400 |
| 2 | ESP32 **GPIO19 / D19** | Pixhawk TELEM pin 3 **RX** | ESP32 → Pixhawk | Yes: `Serial1` TX at 115200 (MAVLink) |
| 3 | Pixhawk TELEM pin 2 **TX** | ESP32 **GPIO18 / D18** | Pixhawk → ESP32 | Opened as `Serial1` RX but **never read**. Optional |
| – | D500 pin 2 **PWM** | not connected | – | The firmware doesn't control motor speed |
| – | Pixhawk TELEM pins 4/5 (CTS/RTS) | not connected | – | No flow control |

### Power and ground

| From | To | Note |
|---|---|---|
| BEC **+5 V** | D500 pin 4 **P5V** | 5 V typical, 4.5–5.5 V allowed |
| BEC **+5 V** | ESP32 **VIN** | DevKit V1's 5 V input. Its onboard AMS1117 makes 3.3 V from it |
| BEC **GND** | D500 pin 3, ESP32 GND, Pixhawk TELEM pin 6 | One shared ground. Without it, the serial signals have no reference and won't work |
| Pixhawk TELEM pin 1 (+5 V) | not connected | The code says to power the LiDAR and ESP32 from a BEC instead |
| Pixhawk POWER1 | the drone's normal power module | Unchanged by this project |

## Things that still need confirming

These can't be checked from the code or documents supplied with the project, so the diagram marks them in amber:

1. **Which TELEM port.** The code only says `PIX_BAUD` "must match SER_TELx_BAUD on PX4". On the Pixhawk 6C, TELEM1, TELEM2 and TELEM3 all have VCC/TX/RX/GND on pins 1/2/3/6, so the wiring is the same for any of them. What matters is that the PX4 parameters in [px4-setup.md](px4-setup.md) match the port you use.
2. **The 5 V BEC.** Model, current rating and what feeds it (normally the flight battery) aren't documented. It must supply about 290 mA for the D500 plus whatever the ESP32 draws, with some headroom.

## Assembly steps

1. **Before you start:** propellers off, battery disconnected.
2. **Make the LiDAR cable.** The D500 has a 4-pin 1.5 mm ZH socket. The Waveshare kit includes a cable and a USB adapter board. Use the cable, not the adapter, when wiring to the ESP32. Count pins using the numbering in the Waveshare documentation.
3. **LiDAR data:** D500 pin 1 (Tx) → ESP32 pin marked **RX2** (GPIO16).
4. **LiDAR PWM:** leave pin 2 unconnected and insulated.
5. **Pixhawk cable.** Use a 6-pin TELEM cable (the Pixhawk 6C comes with several). Only three of its wires are needed:
   - pin 3 (RX) ← ESP32 **D19**
   - pin 2 (TX) → ESP32 **D18** (optional)
   - pin 6 (GND) → common ground
   Cut back and insulate pin 1 (+5 V) so it can't touch anything.
6. **Power:** BEC +5 V → D500 pin 4 and ESP32 VIN. BEC GND → D500 pin 3 and ESP32 GND.
7. **Check with a multimeter** before powering up. There should be no short between +5 V and GND, and continuity on every ground.
8. **First power-up:** the LiDAR should start spinning. Connect the ESP32 over USB and follow [testing.md](testing.md).

## Common mistakes

- **TX to TX.** A transmit pin must always go to a receive pin. ESP32 D19 (TX) goes to the Pixhawk's pin 3 (RX), not pin 2.
- **No shared ground.** Even with separate power supplies, all grounds must be joined.
- **Using the ESP32's "TX2" pin for the LiDAR.** The LiDAR only transmits. Its Tx goes to **RX2** (GPIO16).
- **Feeding 5 V into a GPIO.** All signal pins here are 3.3 V. Only the power pins (P5V, VIN) take 5 V.
