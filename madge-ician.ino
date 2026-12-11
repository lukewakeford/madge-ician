#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include <MIDI.h>
#include "config.h"

Adafruit_USBD_MIDI usb_midi;
MIDI_CREATE_INSTANCE(Adafruit_USBD_MIDI, usb_midi, MIDI);

enum PadState : uint8_t { IDLE, SCAN, MASKED };

struct PadRuntime {
    PadState state;
    uint32_t hitStart;     // micros() when this pad's scan window opened
    int      peak;         // highest reading in the current scan window
    int      lastPeak;     // peak of the previous hit (drives the dynamic threshold)
    bool     noteHeld;
    uint32_t noteOffAt;    // micros()
};

PadRuntime pad[10];
int sample[10];

static inline int partnerOf(int i) {
    if (!(global.pairMask & (1 << (i >> 1)))) return -1;
    int p = i ^ 1;
    return inputs[p].enabled ? p : -1;
}

// Threshold rises right after a hit (proportional to how hard it was) and decays back
// to the user threshold, so after-ring and head/rim bleed are rejected without needing
// a huge static threshold that kills soft playing.
static inline int effectiveThreshold(int i, uint32_t now) {
    int thr = inputs[i].threshold;
    uint32_t window = (uint32_t)inputs[i].maskTime * 3000UL;   // 3x mask, in us
    uint32_t dt = now - pad[i].hitStart;
    if (pad[i].lastPeak > 0 && window > 0 && dt < window) {
        int boost = (int)(((int64_t)pad[i].lastPeak * (window - dt)) / (window * 4));  // up to 25% of last peak
        thr += boost;
    }
    return thr;
}

static void fireNote(int i, int peak, uint32_t now) {
    int thr = inputs[i].threshold;
    int span = max(VEL_CEILING - thr, 1);
    int velocity = 1 + (int)(((int32_t)(peak - thr) * 126L) / span);
    velocity = constrain(velocity, 1, 127);

    if (pad[i].noteHeld) MIDI.sendNoteOff(inputs[i].note, 0, global.midiChannel);
    MIDI.sendNoteOn(inputs[i].note, velocity, global.midiChannel);
    pad[i].noteHeld = true;
    pad[i].noteOffAt = now + NOTE_GATE_MS * 1000UL;
    neopixelWrite(RGB_PIN, inputs[i].r, inputs[i].g, inputs[i].b);
}

static void finishScan(int i, uint32_t now) {
    pad[i].lastPeak = pad[i].peak;
    pad[i].state = MASKED;
}

void setup() {
    loadAllConfigs();

    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);
    // S3 Analog Pins: Adjust these if your PCB uses non-sequential pins
    for (int i = 0; i < 10; i++) pinMode(i + 1, INPUT);

    TinyUSBDevice.setManufacturerDescriptor(MANUF_NAME);
    TinyUSBDevice.setProductDescriptor(DEVICE_NAME);

    MIDI.setHandleSystemExclusive(handleSysEx);
    MIDI.setHandleNoteOn([](byte channel, byte note, byte velocity) {
        if (note == CC_FETCH) sendFullStateToWeb();
    });
    MIDI.begin(MIDI_CHANNEL_OMNI);

    neopixelWrite(RGB_PIN, global.idleR, global.idleG, global.idleB);
}

void loop() {
    MIDI.read();

    // --- 1. Sample every enabled input. Pads that are mid-scan get two reads so the
    //        peak of the (very short) piezo spike is less likely to fall between samples.
    for (int i = 0; i < 10; i++) {
        if (!inputs[i].enabled) { sample[i] = 0; continue; }
        int v = analogRead(i + 1);
        if (pad[i].state == SCAN) v = max(v, (int)analogRead(i + 1));
        sample[i] = v;
    }
    uint32_t now = micros();

    // --- 2. Per-pad state machine
    for (int i = 0; i < 10; i++) {
        if (!inputs[i].enabled) {
            if (pad[i].noteHeld) { MIDI.sendNoteOff(inputs[i].note, 0, global.midiChannel); pad[i].noteHeld = false; }
            pad[i].state = IDLE;
            continue;
        }

        int val = sample[i];
        int partner = partnerOf(i);

        switch (pad[i].state) {
        case IDLE:
            if (val > effectiveThreshold(i, now)) {
                pad[i].state = SCAN;
                pad[i].hitStart = now;
                pad[i].peak = val;
                // Open the partner's window too so both zones are judged over the same
                // interval, even if the partner is still below its own threshold.
                if (partner >= 0 && pad[partner].state == IDLE) {
                    pad[partner].state = SCAN;
                    pad[partner].hitStart = now;
                    pad[partner].peak = sample[partner];
                }
            }
            break;

        case SCAN: {
            if (val > pad[i].peak) pad[i].peak = val;
            int scanMs = max((int)inputs[i].scanTime, MIN_SCAN_MS);
            if (partner >= 0) scanMs = max(scanMs, 6);   // rim/head bleed peaks a little later
            if ((uint32_t)(now - pad[i].hitStart) < (uint32_t)scanMs * 1000UL) break;

            // Window closed. For a stereo pair, resolve both zones together (lower index does it).
            if (partner >= 0 && pad[partner].state == SCAN) {
                if (i > partner) break;                  // partner resolves us when it closes
                int a = i, b = partner;
                int pa = pad[a].peak, pb = pad[b].peak;
                int win = (pa >= pb) ? a : b, lose = (win == a) ? b : a;
                int pw = pad[win].peak, pl = pad[lose].peak;

                if (pw > inputs[win].threshold) fireNote(win, pw, now);
                if (pl > inputs[lose].threshold && (int32_t)pl * 100 >= (int32_t)pw * global.crosstalk) {
                    fireNote(lose, pl, now);
                } else {
                    // Bleed: remember it as if the loser had been hit that hard so it stays quiet
                    pad[lose].peak = max(pl, (int)((int32_t)pw * global.crosstalk / 100));
                }
                finishScan(a, now); finishScan(b, now);
                pad[a].hitStart = pad[b].hitStart = pad[i].hitStart;
            } else {
                if (pad[i].peak > inputs[i].threshold) fireNote(i, pad[i].peak, now);
                finishScan(i, now);
            }
            break;
        }

        case MASKED: {
            uint32_t dt = now - pad[i].hitStart;
            bool maskDone = dt >= (uint32_t)inputs[i].maskTime * 1000UL;
            // Re-arm once the mask has elapsed AND the signal has settled below threshold
            // (or after a hard timeout so a DC-offset pad can't lock up forever).
            if ((maskDone && val <= inputs[i].threshold) || dt > 2000000UL) pad[i].state = IDLE;
            break;
        }
        }

        // --- 3. Non-blocking note off / LED restore
        if (pad[i].noteHeld && (int32_t)(now - pad[i].noteOffAt) >= 0) {
            MIDI.sendNoteOff(inputs[i].note, 0, global.midiChannel);
            pad[i].noteHeld = false;
            neopixelWrite(RGB_PIN, global.idleR, global.idleG, global.idleB);
        }
    }
}
