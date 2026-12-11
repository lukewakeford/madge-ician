#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// Device Identity
#define DEVICE_NAME   "Madge-ician"
#define MANUF_NAME    "console.lukewakeford.co.uk"
#define RGB_PIN       21

// MIDI Constants
#define CC_FETCH      127
#define PREFS_NAME    "magician-v2"

// Trigger engine tuning
#define ADC_MAX        4095   // ESP32-S3 ADC is 12-bit; thresholds are in raw ADC counts
#define VEL_CEILING    2047   // Peak (raw counts) that maps to velocity 127
#define MIN_SCAN_MS    2
#define NOTE_GATE_MS   50     // How long after Note On before Note Off is sent

// Global Device Settings
struct GlobalConfig {
  int midiChannel;
  int idleR;
  int idleG;
  int idleB;
  int crosstalk;   // 0-100: a stereo pair's weaker zone must reach this % of the stronger zone to fire
  int pairMask;    // bit n set = inputs (2n, 2n+1) are the head/rim of one stereo pad
};

// Per-Pad Settings
struct InputConfig {
  bool enabled;
  int note;
  int threshold;
  int maskTime;
  int scanTime;
  int r, g, b;
};

// Function Prototypes
void saveAllConfigs();
void loadAllConfigs();
void handleSysEx(byte* array, unsigned size);
void sendFullStateToWeb();

// External variables (defined in storage.cpp)
extern InputConfig inputs[10];
extern GlobalConfig global;

#endif