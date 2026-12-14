#pragma once
// Minimal stand-in for the Arduino/ESP32 API so the sketch can be compiled and run on a PC.
// Only what d500_px4_bridge.ino uses is implemented. Serial ports are in-memory buffers.
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <math.h>
#include <vector>
#include <stdarg.h>
#define SERIAL_8N1 0
extern uint32_t fake_ms;
inline uint32_t millis(){return fake_ms;}
inline uint32_t micros(){return fake_ms*1000;}
struct HardwareSerial {
  std::vector<uint8_t> in; size_t pos=0; std::vector<uint8_t> out;
  void begin(unsigned long, int=0, int=-1, int=-1){}
  void setRxBufferSize(size_t){}
  int available(){return pos<in.size();}
  int read(){return in[pos++];}
  size_t write(const uint8_t*b,size_t n){out.insert(out.end(),b,b+n);return n;}
  void println(const char*s){printf("%s\n",s);}
  void printf(const char*f,...){va_list a;va_start(a,f);vprintf(f,a);va_end(a);}
};
extern HardwareSerial Serial, Serial1, Serial2;
