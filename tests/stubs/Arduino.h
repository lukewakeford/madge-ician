#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
using byte = uint8_t;
using std::max;
template <typename T> T constrain(T v, T lo, T hi) { return std::min(std::max(v, lo), hi); }
inline uint32_t fakeMicros = 0;
inline int analogValues[11] = {};
inline int lastColor[3] = {};
inline uint32_t micros() { return fakeMicros; }
inline uint32_t millis() { return fakeMicros / 1000; }
inline int analogRead(int pin) { return analogValues[pin]; }
inline void analogReadResolution(int) {}
inline void analogSetAttenuation(int) {}
inline void pinMode(int, int) {}
inline void neopixelWrite(int, int r, int g, int b) { lastColor[0] = r; lastColor[1] = g; lastColor[2] = b; }
inline void delay(int) {}
#define INPUT 0
#define INPUT_PULLUP 1
#define ADC_11db 0
