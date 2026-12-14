// host_test.cpp
// Runs the unmodified firmware sketch on a PC. It feeds fake D500 packets
// into the "LiDAR" serial port, then decodes the MAVLink bytes the sketch
// wrote to the "Pixhawk" serial port and checks them.
//
// Build (from the repository root):
//   g++ -std=gnu++17 -I tools/host_test tools/host_test/host_test.cpp -o host_test
//   ./host_test

#include "Arduino.h"
uint32_t fake_ms = 0;
HardwareSerial Serial, Serial1, Serial2;

// Pull in the real sketch, exactly as it is in the firmware folder.
#include "../../firmware/d500_px4_bridge/d500_px4_bridge.ino"

// Build one 47-byte D500 packet: 12 points between startA and endA (0.01 deg), all at `mm`.
static void makePacket(uint16_t startA, uint16_t endA, uint16_t mm, std::vector<uint8_t> &out) {
  uint8_t p[47] = {0x54, 0x2C, 0, 0};
  p[4] = startA & 0xFF; p[5] = startA >> 8;
  for (int i = 0; i < 12; i++) {
    p[6 + i * 3] = mm & 0xFF; p[7 + i * 3] = mm >> 8; p[8 + i * 3] = 200;
  }
  p[42] = endA & 0xFF; p[43] = endA >> 8;
  p[46] = crc8(p, 46);
  out.insert(out.end(), p, p + 47);
}

static int failures = 0;
static void check(bool ok, const char *what) {
  printf("[%s] %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) failures++;
}

int main() {
  setup();

  // Two full revolutions. Everything is 5.0 m away except a 1.0 m object
  // roughly 88..96 deg to the right of the lidar's zero mark.
  for (int rev = 0; rev < 2; rev++)
    for (int s = 0; s < 36000; s += 800) {
      uint16_t mm = (s >= 8500 && s < 9500) ? 1000 : 5000;
      makePacket(s, (s + 799) % 36000, mm, Serial2.in);
    }
  makePacket(0, 799, 5000, Serial2.in);  // start of a third revolution closes the second

  fake_ms = 100;  loop();   // parse everything
  fake_ms = 1001; loop();   // heartbeat + debug line (+ a stale "unknown" message, see README)

  mavlink_message_t m; mavlink_status_t st;
  int heartbeats = 0, obstacles = 0;
  mavlink_obstacle_distance_t first{};
  for (uint8_t b : Serial1.out) {
    if (!mavlink_parse_char(MAVLINK_COMM_0, b, &m, &st)) continue;
    if (m.msgid == MAVLINK_MSG_ID_HEARTBEAT) heartbeats++;
    if (m.msgid == MAVLINK_MSG_ID_OBSTACLE_DISTANCE) {
      if (obstacles == 0) mavlink_msg_obstacle_distance_decode(&m, &first);
      obstacles++;
    }
  }
  printf("heartbeats=%d obstacle_distance=%d\n", heartbeats, obstacles);
  printf("first scan: F=%u R(17,18,19)=%u,%u,%u B=%u L=%u\n", first.distances[0], first.distances[17],
         first.distances[18], first.distances[19], first.distances[36], first.distances[54]);

  check(crcErr == 0 && okCount == 91, "all 91 packets pass CRC");
  check(scanCount == 2, "two revolutions published");
  check(heartbeats == 1, "one HEARTBEAT after 1 s");
  check(obstacles >= 2, "OBSTACLE_DISTANCE messages sent");
  check(first.frame == MAV_FRAME_BODY_FRD && first.increment == 5, "body frame, 5 deg sectors");
  check(first.min_distance == 20 && first.max_distance == 1200, "min/max range 20..1200 cm");
  check(first.distances[0] == 500 && first.distances[36] == 500, "front and back read 500 cm");
  check(first.distances[18] == 100 && first.distances[19] == 100, "object at ~90 deg lands in slots 18/19 at 100 cm");
  return failures ? 1 : 0;
}
