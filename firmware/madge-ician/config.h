#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// Device Identity
#define DEVICE_NAME   "Madge-ician"
#define MANUF_NAME    "madge.lukewakeford.co.uk"
#define RGB_PIN       21

// MIDI Constants
#define CC_FETCH      127
#define PREFS_NAME    "magician-v2"

// Trigger engine tuning
#define ADC_MAX        4095   // ESP32-S3 ADC is 12-bit; thresholds are in raw ADC counts
#define VEL_CEILING    2047   // Peak (raw counts) that maps to velocity 127
#define MIN_SCAN_MS    2
#define NOTE_GATE_MS   50     // How long after Note On before Note Off is sent

// Rim switch (input 2 with pull-up): raw ADC level classes
#define RIM_LEFT_MAX     400    // below this = left switch (about 0.5k to ground)
#define RIM_RIGHT_MAX    2600   // below this = right switch (about 10k to ground)
#define RIM_LOOKBACK_US  40000UL // a switch closure this recent counts for a head hit

// Serial debug (115200). Set DEBUG_LOG to 0 for release builds.
#define DEBUG_LOG      0
#define DEBUG_PAD      1      // 0-based input whose raw waveform is captured
#define DEBUG_TRIG     40     // raw counts that start a waveform capture
#define DEBUG_SAMPLES  160

// Global Device Settings
struct GlobalConfig {
  int midiChannel;
  int idleR;
  int idleG;
  int idleB;
  int crosstalk;   // 0-100: a stereo pair's weaker zone must reach this % of the stronger zone to fire
  int pairMask;    // bit n set = inputs (2n, 2n+1) are the head/rim of one stereo pad
  int rimSwitch;   // 1 = inputs 1+2 are a head piezo + rim switches (input 2 is read as a DC level)
  int rimNoteR;    // note for the right-hand rim switch (left uses input 2's note)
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

enum UtilityMode : uint8_t { UTILITY_OFF, CC_FIXED, CC_VELOCITY, CC_TOGGLE, PROGRAM_CHANGE };
constexpr int UTILITY_ZONES = 11; // physical inputs 0-9, plus right rim at 10
struct UtilityConfig {
  uint8_t mode = UTILITY_OFF;
  uint8_t channel = 0; // 0 follows the global MIDI channel
  uint8_t number = 0; // CC number or zero-based program
  uint8_t value = 127;
  uint8_t alternate = 0;
  uint8_t noteEnabled = 1;
};

// Function Prototypes
void saveAllConfigs();
void loadAllConfigs();
void handleSysEx(byte* array, unsigned size);
void sendFullStateToWeb();
void applyPinModes();
void setMetering(bool enabled);
void resetUtilityToggle(int zone);

// External variables (defined in storage.cpp)
extern InputConfig inputs[10];
extern GlobalConfig global;
extern int rimRightColor[3];
extern UtilityConfig utilities[UTILITY_ZONES];

#endif