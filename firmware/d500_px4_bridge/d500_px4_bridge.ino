// d500_px4_bridge.ino
// LDROBOT D500 -> ESP32 -> PX4 (OBSTACLE_DISTANCE) for Collision Prevention
//
// Needs the MAVLink C headers: clone https://github.com/mavlink/c_library_v2
// into this sketch folder so you have d500_px4_bridge/c_library_v2/common/mavlink.h
//
// Wiring (all 3.3V logic):
//   D500 TX      -> ESP32 GPIO16 (LIDAR_RX_PIN)
//   ESP32 GPIO19 -> Pixhawk RX   (PIX_TX_PIN)
//   ESP32 GPIO18 <- Pixhawk TX   (PIX_RX_PIN)
//   Common GND between lidar, ESP32 and Pixhawk. Power lidar + ESP32 from a 5V BEC.

#include <Arduino.h>
#include "c_library_v2/common/mavlink.h"

// ---------------- CONFIG ----------------
#define LIDAR_RX_PIN 16
const uint32_t LIDAR_BAUD = 230400;

#define PIX_RX_PIN 18
#define PIX_TX_PIN 19
const uint32_t PIX_BAUD = 115200;   // must match SER_TELx_BAUD on PX4

// Angle of the lidar's zero mark, measured clockwise (seen from above) from the drone's nose.
const float MOUNT_OFFSET_DEG = 0.0f;
// Set true if left/right come out swapped on the bench test.
const bool FLIP_DIRECTION = false;

// Range limits in cm. Readings outside are treated as "no obstacle".
// MIN also masks the drone's own props/frame if they show up in the scan.
const uint16_t MIN_RANGE_CM = 20;
const uint16_t MAX_RANGE_CM = 1200;

// If no full scan for this long, tell PX4 "unknown" in every sector.
const uint32_t STALE_MS = 500;

const uint8_t MAV_SYS = 1;                       // match MAV_SYS_ID on PX4
const uint8_t MAV_COMP = MAV_COMP_ID_ONBOARD_COMPUTER;
// ----------------------------------------

HardwareSerial &lidar = Serial2;
HardwareSerial &pix = Serial1;

static const uint8_t NUM_SLOTS = 72;  // 72 x 5 deg = 360
static const float SLOT_DEG = 5.0f;

uint16_t slotMin[NUM_SLOTS];
bool slotSeen[NUM_SLOTS];
uint16_t lastOut[NUM_SLOTS];

uint8_t pkt[47];
uint8_t pktIdx = 0;

uint16_t lastStart = 0;
bool haveLast = false;

uint32_t lastScanMs = 0, lastHbMs = 0, lastStaleMs = 0, lastDbgMs = 0;
uint32_t okCount = 0, crcErr = 0, scanCount = 0;

// CRC8 used by LDROBOT packets: poly 0x4D, init 0, no reflection
uint8_t crc8(const uint8_t *d, size_t n) {
  uint8_t c = 0;
  while (n--) {
    c ^= *d++;
    for (uint8_t i = 0; i < 8; i++) {
      c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x4D) : (uint8_t)(c << 1);
    }
  }
  return c;
}

void resetBins() {
  for (uint8_t i = 0; i < NUM_SLOTS; i++) {
    slotMin[i] = 0xFFFF;
    slotSeen[i] = false;
  }
}

void sendObstacle(const uint16_t *distances) {
  mavlink_message_t msg;
  uint8_t buf[MAVLINK_MAX_PACKET_LEN];
  mavlink_msg_obstacle_distance_pack(
      MAV_SYS, MAV_COMP, &msg,
      (uint64_t)micros(),
      MAV_DISTANCE_SENSOR_LASER,
      distances,
      (uint8_t)SLOT_DEG,        // increment
      MIN_RANGE_CM,
      MAX_RANGE_CM,
      0.0f,                      // increment_f (unused, increment is set)
      0.0f,                      // angle_offset
      MAV_FRAME_BODY_FRD);
  uint16_t len = mavlink_msg_to_send_buffer(buf, &msg);
  pix.write(buf, len);
}

void sendHeartbeat() {
  mavlink_message_t msg;
  uint8_t buf[MAVLINK_MAX_PACKET_LEN];
  mavlink_msg_heartbeat_pack(MAV_SYS, MAV_COMP, &msg,
                             MAV_TYPE_ONBOARD_CONTROLLER, MAV_AUTOPILOT_INVALID,
                             0, 0, MAV_STATE_ACTIVE);
  uint16_t len = mavlink_msg_to_send_buffer(buf, &msg);
  pix.write(buf, len);
}

// Called once per completed 360 deg revolution
void publishScan() {
  for (uint8_t i = 0; i < NUM_SLOTS; i++) {
    if (!slotSeen[i]) lastOut[i] = UINT16_MAX;                 // no data in this sector
    else if (slotMin[i] == 0xFFFF) lastOut[i] = MAX_RANGE_CM + 1;  // measured, nothing in range
    else lastOut[i] = slotMin[i];
  }
  sendObstacle(lastOut);
  lastScanMs = millis();
  scanCount++;
  resetBins();
}

void addPoint(float angleDeg, uint16_t mm) {
  float a = angleDeg;
  if (FLIP_DIRECTION) a = 360.0f - a;
  a += MOUNT_OFFSET_DEG;
  a = fmodf(a, 360.0f);
  if (a < 0) a += 360.0f;

  // Slot 0 is centred on the nose (covers -2.5..+2.5 deg)
  uint8_t slot = ((int)((a + SLOT_DEG / 2.0f) / SLOT_DEG)) % NUM_SLOTS;
  slotSeen[slot] = true;

  uint16_t cm = mm / 10;
  if (mm == 0 || cm < MIN_RANGE_CM || cm > MAX_RANGE_CM) return;
  if (cm < slotMin[slot]) slotMin[slot] = cm;
}

// Packet layout (47 bytes):
// [0]=0x54 [1]=0x2C [2..3]=speed [4..5]=start angle (0.01 deg)
// [6..41]=12 x (dist_mm u16, intensity u8) [42..43]=end angle [44..45]=timestamp [46]=CRC8
void handlePacket() {
  uint16_t startA = pkt[4] | (pkt[5] << 8);
  uint16_t endA = pkt[42] | (pkt[43] << 8);

  // Start angle only increases within a revolution; a drop means a new one began
  if (haveLast && startA < lastStart) publishScan();
  lastStart = startA;
  haveLast = true;

  int32_t span = (int32_t)endA - (int32_t)startA;
  if (span < 0) span += 36000;

  for (uint8_t i = 0; i < 12; i++) {
    uint16_t mm = pkt[6 + i * 3] | (pkt[7 + i * 3] << 8);
    float a = ((float)startA + (float)span * i / 11.0f) * 0.01f;
    addPoint(a, mm);
  }
}

void feed(uint8_t b) {
  if (pktIdx == 0) {
    if (b == 0x54) pkt[pktIdx++] = b;
    return;
  }
  if (pktIdx == 1) {
    if (b == 0x2C) {
      pkt[pktIdx++] = b;
    } else {
      pktIdx = 0;
      if (b == 0x54) pkt[pktIdx++] = b;
    }
    return;
  }
  pkt[pktIdx++] = b;
  if (pktIdx == 47) {
    pktIdx = 0;
    if (crc8(pkt, 46) == pkt[46]) {
      okCount++;
      handlePacket();
    } else {
      crcErr++;
    }
  }
}

void setup() {
  Serial.begin(115200);  // USB debug
  lidar.setRxBufferSize(1024);
  lidar.begin(LIDAR_BAUD, SERIAL_8N1, LIDAR_RX_PIN, -1);
  pix.begin(PIX_BAUD, SERIAL_8N1, PIX_RX_PIN, PIX_TX_PIN);
  resetBins();
  for (uint8_t i = 0; i < NUM_SLOTS; i++) lastOut[i] = UINT16_MAX;
  Serial.println("D500 -> PX4 bridge started");
}

void loop() {
  while (lidar.available()) feed((uint8_t)lidar.read());

  uint32_t now = millis();

  if (now - lastHbMs >= 1000) {
    sendHeartbeat();
    lastHbMs = now;
  }

  // Lidar dead or unplugged: report "unknown" everywhere so PX4 doesn't trust old data
  if (now - lastScanMs > STALE_MS && now - lastStaleMs >= 100) {
    uint16_t unknown[NUM_SLOTS];
    for (uint8_t i = 0; i < NUM_SLOTS; i++) unknown[i] = UINT16_MAX;
    sendObstacle(unknown);
    lastStaleMs = now;
  }

  // Bench debug over USB: front / right / back / left in cm (65535 = no data, 1201 = clear)
  if (now - lastDbgMs >= 1000) {
    Serial.printf("pkts ok=%lu crcErr=%lu scans=%lu | F=%u R=%u B=%u L=%u\n",
                  okCount, crcErr, scanCount,
                  lastOut[0], lastOut[18], lastOut[36], lastOut[54]);
    lastDbgMs = now;
  }
}
