#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include <MIDI.h>
#include <Preferences.h>
#include "config.h"
#include "driver/gpio.h"

extern Adafruit_USBD_MIDI usb_midi;
extern MIDI_NAMESPACE::MidiInterface<Adafruit_USBD_MIDI> MIDI;
Preferences prefs;

GlobalConfig global = {1, 50, 50, 50, 50, 0, 1, 63};
int rimRightColor[3] = {0, 255, 0};
UtilityConfig utilities[UTILITY_ZONES];
InputConfig inputs[10] = {
  {true, 60, 250, 80, 5, 255, 0, 0},   {true, 62, 250, 80, 5, 0, 255, 0},
  {false, 64, 250, 80, 5, 0, 0, 255},   {false, 65, 250, 80, 5, 255, 255, 0},
  {false, 67, 250, 80, 5, 0, 255, 255}, {false, 69, 250, 80, 5, 255, 0, 255},
  {false, 71, 250, 80, 5, 255, 255, 255}, {false, 72, 250, 80, 5, 255, 128, 0},
  {false, 74, 250, 80, 5, 128, 0, 255}, {false, 76, 250, 80, 5, 0, 128, 255}
};

void saveAllConfigs() {
    prefs.begin(PREFS_NAME, false);
    prefs.putBytes("global", &global, sizeof(GlobalConfig));
    prefs.putBytes("inputs", &inputs, sizeof(inputs));
    prefs.putBytes("rimRightColor", rimRightColor, sizeof(rimRightColor));
    prefs.putBytes("utilities-v1", utilities, sizeof(utilities));
    prefs.end();
}

void loadAllConfigs() {
    prefs.begin(PREFS_NAME, true);
    if (prefs.isKey("global")) {
        // Older firmware stored a shorter struct; copy what is there, keep defaults for the rest
        size_t len = prefs.getBytesLength("global");
        if (len > sizeof(GlobalConfig)) len = sizeof(GlobalConfig);
        prefs.getBytes("global", &global, len);
        prefs.getBytes("inputs", &inputs, sizeof(inputs));
    }
    if (prefs.getBytesLength("rimRightColor") == sizeof(rimRightColor)) {
        prefs.getBytes("rimRightColor", rimRightColor, sizeof(rimRightColor));
    } else {
        rimRightColor[0] = inputs[1].r;
        rimRightColor[1] = inputs[1].g;
        rimRightColor[2] = inputs[1].b;
    }
    if (prefs.getBytesLength("utilities-v1") == sizeof(utilities)) {
        prefs.getBytes("utilities-v1", utilities, sizeof(utilities));
    }
    prefs.end();
}

static void sendUtilitiesToWeb() {
    byte dump[4 + UTILITY_ZONES * 6];
    int pos = 0;
    dump[pos++] = 0xF0; dump[pos++] = 0x7D; dump[pos++] = 0x08;
    for (const auto& u : utilities) {
        dump[pos++] = u.mode; dump[pos++] = u.channel; dump[pos++] = u.number;
        dump[pos++] = u.value; dump[pos++] = u.alternate; dump[pos++] = u.noteEnabled;
    }
    dump[pos++] = 0xF7;
    usb_midi.write(dump, pos);
}

void sendFullStateToWeb() {
    byte dump[200]; // Increased buffer size for safety
    int pos = 0;
    
    dump[pos++] = 0xF0; 
    dump[pos++] = 0x7D; 
    dump[pos++] = 0x04; 
    
    auto split = [&](int val) {
        dump[pos++] = (val >> 7) & 0x7F;
        dump[pos++] = val & 0x7F;
    };

    dump[pos++] = global.midiChannel & 0x7F;
    split(global.idleR);
    split(global.idleG);
    split(global.idleB);

    for (int i = 0; i < 10; i++) {
        dump[pos++] = inputs[i].enabled ? 1 : 0;
        dump[pos++] = inputs[i].note & 0x7F;
        split(inputs[i].threshold);
        split(inputs[i].maskTime);
        dump[pos++] = inputs[i].scanTime & 0x7F;
        split(inputs[i].r);
        split(inputs[i].g);
        split(inputs[i].b);
    }

    dump[pos++] = global.crosstalk & 0x7F;
    dump[pos++] = global.pairMask & 0x7F;
    dump[pos++] = global.rimSwitch ? 1 : 0;
    dump[pos++] = global.rimNoteR & 0x7F;
    for (int color : rimRightColor) split(color);

    dump[pos++] = 0xF7; 
    usb_midi.write(dump, pos);
    sendUtilitiesToWeb();
}

void handleSysEx(byte* array, unsigned size) {
    if (size < 3 || array[1] != 0x7D) return; 
    byte type = array[2];
#if DEBUG_LOG
    if (type != 0x02) Serial.printf("SYSEX type=%d size=%u\n", type, size);
#endif

    if (type == 0x01) { // Live Pad Update
        int i = array[3];
        if (i < 10) {
            inputs[i].enabled = array[4] > 0; // Parse Enabled Flag
            inputs[i].note = array[5];
            inputs[i].threshold = (array[6] << 7) | array[7];
            inputs[i].maskTime = (array[8] << 7) | array[9];
            inputs[i].scanTime = array[10];
            inputs[i].r = (array[11] << 7) | array[12];
            inputs[i].g = (array[13] << 7) | array[14];
            inputs[i].b = (array[15] << 7) | array[16];
        }
    } else if (type == 0x02) { // Global Update
        global.midiChannel = constrain((int)array[3], 1, 16);
        global.idleR = (array[4] << 7) | array[5];
        global.idleG = (array[6] << 7) | array[7];
        global.idleB = (array[8] << 7) | array[9];
        if (size >= 13) {  // newer console also sends crosstalk + stereo pair mask
            global.crosstalk = array[10];
            global.pairMask = array[11];
        }
        if (size >= 15) {  // rim switch mode + right-switch note
            global.rimSwitch = array[12] ? 1 : 0;
            global.rimNoteR = array[13] & 0x7F;
            if (!global.rimSwitch) gpio_pullup_dis(GPIO_NUM_2);   // the trigger loop re-asserts it while rim mode is on
        }
        if (size >= 21) {
            for (int i = 0; i < 3; i++)
                rimRightColor[i] = constrain((int)((array[14 + i * 2] << 7) | array[15 + i * 2]), 0, 255);
        }
#if DEBUG_LOG
        Serial.printf("SYSEX global size=%u ch=%d idle=%d,%d,%d xtalk=%d pairMask=%d rimSwitch=%d rimNoteR=%d\n",
                      size, global.midiChannel, global.idleR, global.idleG, global.idleB,
                      global.crosstalk, global.pairMask, global.rimSwitch, global.rimNoteR);
#endif
        neopixelWrite(RGB_PIN, global.idleR, global.idleG, global.idleB);
    } else if (type == 0x03) { // Save
        saveAllConfigs();
        neopixelWrite(RGB_PIN, 0, 255, 0); delay(100);
        neopixelWrite(RGB_PIN, global.idleR, global.idleG, global.idleB);
    } else if (type == 0x05 && size == 5) { // Metering subscription / heartbeat
        setMetering(array[3] != 0);
    } else if (type == 0x07) {
        // Validate the entire update before changing any setting.
        if (size != 11 || array[10] != 0xF7 || array[3] >= UTILITY_ZONES ||
            array[4] > PROGRAM_CHANGE || array[5] > 16 || array[6] > 127 ||
            array[7] > 127 || array[8] > 127 || array[9] > 1) {
#if DEBUG_LOG
            Serial.println("Invalid utility update");
#endif
            return;
        }
        int zone = array[3];
        utilities[zone] = {array[4], array[5], array[6], array[7], array[8], array[9]};
        resetUtilityToggle(zone);
    }
}