#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include <MIDI.h>
#include "config.h"
#include "driver/gpio.h"

Adafruit_USBD_MIDI usb_midi;
MIDI_CREATE_INSTANCE(Adafruit_USBD_MIDI, usb_midi, MIDI);

enum PadState : uint8_t { IDLE, SCAN, MASKED };

struct PadRuntime {
    PadState state;
    uint32_t hitStart;     // micros() when this pad's scan window opened
    int      peak;         // highest reading in the current scan window
    int      lastPeak;     // peak of the previous hit (drives the dynamic threshold)
    bool     noteHeld;
    uint8_t  curNote;      // note currently sounding (rim switches change it per hit)
    uint8_t  curChannel;
    bool     flashActive;
    uint32_t noteOffAt;    // micros()
};

PadRuntime pad[10];
int sample[10];
static bool utilityToggle[UTILITY_ZONES];

void resetUtilityToggle(int zone) {
    utilityToggle[zone] = false;
}

static void sendUtility(int zone, int velocity) {
    const auto& u = utilities[zone];
    int channel = u.channel ? u.channel : global.midiChannel;
    switch (u.mode) {
    case CC_FIXED: MIDI.sendControlChange(u.number, u.value, channel); break;
    case CC_VELOCITY: MIDI.sendControlChange(u.number, velocity, channel); break;
    case CC_TOGGLE:
        MIDI.sendControlChange(u.number, utilityToggle[zone] ? u.alternate : u.value, channel);
        utilityToggle[zone] = !utilityToggle[zone];
        break;
    case PROGRAM_CHANGE: MIDI.sendProgramChange(u.number, channel); break;
    default: break;
    }
}

static bool metering = false;
static uint32_t meterHeartbeat, meterLastReport;
static uint16_t meterPeaks[10], meterHits;
static uint8_t meterRingClass;

void setMetering(bool enabled) {
    if (enabled && !metering) {
        memset(meterPeaks, 0, sizeof(meterPeaks));
        meterHits = 0;
        meterLastReport = millis();
    }
    metering = enabled;
    meterHeartbeat = millis();
}

// Rim switch state (input 2 read as a DC level with a pull-up)
static int      ringLevel = 4095;
static uint8_t  ringPrevCls = 0;
static uint32_t ringLeftAt = 0, ringRightAt = 0;   // micros() of the last confirmed closure

#if DEBUG_LOG
static uint16_t dbgMax[10];
static uint32_t dbgLastReport, dbgLoops;
static uint16_t dbgVal[DEBUG_SAMPLES], dbgTs[DEBUG_SAMPLES];
static int dbgN = 0;
static uint32_t dbgT0;
static int dbgRingMin = 4095;
#endif

static inline int partnerOf(int i) {
    if (global.rimSwitch && i < 2) return -1;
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

    int note = inputs[i].note;
    int r = inputs[i].r, g = inputs[i].g, b = inputs[i].b;
    char zone = 'H';
    if (i == 0 && global.rimSwitch && inputs[1].enabled) {
        if (ringLeftAt && (uint32_t)(now - ringLeftAt) < RIM_LOOKBACK_US) zone = 'L';
        else if (ringRightAt && (uint32_t)(now - ringRightAt) < RIM_LOOKBACK_US) zone = 'R';
        if (zone != 'H') {
            note = (zone == 'L') ? inputs[1].note : global.rimNoteR;
            if (zone == 'L') {
                r = inputs[1].r; g = inputs[1].g; b = inputs[1].b;
            } else {
                r = rimRightColor[0]; g = rimRightColor[1]; b = rimRightColor[2];
            }
        }
    }

    int utilityZone = zone == 'L' ? 1 : (zone == 'R' ? 10 : i);
    if (pad[i].noteHeld) MIDI.sendNoteOff(pad[i].curNote, 0, pad[i].curChannel);
    pad[i].noteHeld = utilities[utilityZone].noteEnabled;
    if (pad[i].noteHeld) {
        MIDI.sendNoteOn(note, velocity, global.midiChannel);
        pad[i].curNote = note;
        pad[i].curChannel = global.midiChannel;
    }
    sendUtility(utilityZone, velocity);
    if (metering) {
        meterHits |= 1U << i;
        if (zone != 'H') meterHits |= 1U << 1;
    }
    pad[i].flashActive = true;
    pad[i].noteOffAt = now + NOTE_GATE_MS * 1000UL;
    neopixelWrite(RGB_PIN, r, g, b);
#if DEBUG_LOG
    Serial.printf("FIRE pad=%d note=%d zone=%c vel=%d peak=%d thr=%d ring=%d\n", i, note, zone, velocity, peak, thr, ringLevel);
#endif
}

static void updateRing(uint32_t now) {
    ringLevel = analogRead(2);
    // analogRead (re)configures the pin and drops the pull-up, so assert it after every read
    gpio_pullup_en(GPIO_NUM_2);
    // Forget old closures so a stale timestamp can't alias into the window when micros() wraps (~71 min)
    if (ringLeftAt && (uint32_t)(now - ringLeftAt) > RIM_LOOKBACK_US) ringLeftAt = 0;
    if (ringRightAt && (uint32_t)(now - ringRightAt) > RIM_LOOKBACK_US) ringRightAt = 0;
    uint8_t cls = ringLevel < RIM_LEFT_MAX ? 1 : (ringLevel < RIM_RIGHT_MAX ? 2 : 0);
    // Two consecutive samples in the same class, so a transition glitch isn't mistaken for the right switch
    if (cls == ringPrevCls) {
        meterRingClass = cls;
        if (cls == 1) ringLeftAt = now;
        else if (cls == 2) ringRightAt = now;
    }
    ringPrevCls = cls;
}

static void finishScan(int i, uint32_t now) {
    pad[i].lastPeak = pad[i].peak;
    pad[i].state = MASKED;
}

void applyPinModes() {
    // S3 Analog Pins: Adjust these if your PCB uses non-sequential pins
    for (int i = 0; i < 10; i++) pinMode(i + 1, INPUT);
    if (global.rimSwitch) pinMode(2, INPUT_PULLUP);
}

void setup() {
#if DEBUG_LOG
    Serial.begin(115200);
#endif
    loadAllConfigs();

    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);
    applyPinModes();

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
        if (!inputs[i].enabled || (i == 1 && global.rimSwitch)) { sample[i] = 0; continue; }
        int v = analogRead(i + 1);
        if (pad[i].state == SCAN) v = max(v, (int)analogRead(i + 1));
        sample[i] = v;
    }
    uint32_t now = micros();
    if (global.rimSwitch && inputs[1].enabled) updateRing(now);

    if (metering) {
        uint32_t ms = millis();
        if ((uint32_t)(ms - meterHeartbeat) >= 5000) {
            metering = false;
        } else {
            for (int i = 0; i < 10; i++) meterPeaks[i] = max((int)meterPeaks[i], sample[i]);
        }
    }

#if DEBUG_LOG
    dbgLoops++;
    for (int i = 0; i < 10; i++) if (sample[i] > dbgMax[i]) dbgMax[i] = sample[i];

    // In rim-switch mode the captured signal is how far the ring has been pulled below 3500
    int dbgSig = (global.rimSwitch && DEBUG_PAD == 1) ? (ringLevel < 3500 ? 3500 - ringLevel : 0) : sample[DEBUG_PAD];
    if (ringLevel < dbgRingMin) dbgRingMin = ringLevel;
    if (dbgN == 0 && dbgSig > DEBUG_TRIG) { dbgT0 = now; dbgN = 1; dbgVal[0] = dbgSig; dbgTs[0] = 0; }
    else if (dbgN > 0 && dbgN < DEBUG_SAMPLES) { dbgVal[dbgN] = dbgSig; dbgTs[dbgN] = (uint16_t)(now - dbgT0); dbgN++; }
    if (dbgN >= DEBUG_SAMPLES) {
        Serial.printf("WAVE pad=%d thr=%d (us:val)\n", DEBUG_PAD, inputs[DEBUG_PAD].threshold);
        for (int k = 0; k < DEBUG_SAMPLES; k++) Serial.printf("%u:%u ", dbgTs[k], dbgVal[k]);
        Serial.println("\nEND");
        dbgN = 0;
    }

    if (now - dbgLastReport >= 1000000UL) {
        Serial.printf("[1s] loops=%u pairMask=0x%x xtalk=%d ch=%d rimSwitch=%d rimNoteR=%d ringNow=%d ringMin=%d\n", dbgLoops, global.pairMask, global.crosstalk, global.midiChannel, global.rimSwitch, global.rimNoteR, ringLevel, dbgRingMin);
        dbgRingMin = 4095;
        for (int i = 0; i < 10; i++)
            Serial.printf("  p%d %s note=%d thr=%d mask=%d scan=%d max=%d\n", i, inputs[i].enabled ? "on " : "OFF",
                          inputs[i].note, inputs[i].threshold, inputs[i].maskTime, inputs[i].scanTime, dbgMax[i]);
        memset(dbgMax, 0, sizeof(dbgMax));
        dbgLoops = 0;
        dbgLastReport = now;
    }
#endif

    // --- 2. Per-pad state machine
    for (int i = 0; i < 10; i++) {
        if (i == 1 && global.rimSwitch) { pad[1].state = IDLE; continue; }
        if (!inputs[i].enabled) {
            if (pad[i].noteHeld) { MIDI.sendNoteOff(pad[i].curNote, 0, pad[i].curChannel); pad[i].noteHeld = false; }
            if (pad[i].flashActive) { neopixelWrite(RGB_PIN, global.idleR, global.idleG, global.idleB); pad[i].flashActive = false; }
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
#if DEBUG_LOG
                Serial.printf("PAIR p%d=%d (thr %d)  p%d=%d (thr %d)\n", a, pa, inputs[a].threshold, b, pb, inputs[b].threshold);
#endif
                int win = (pa >= pb) ? a : b, lose = (win == a) ? b : a;
                int pw = pad[win].peak, pl = pad[lose].peak;

                if (pw > inputs[win].threshold) fireNote(win, pw, now);
                if (pl > inputs[lose].threshold && (int32_t)pl * 100 >= (int32_t)pw * global.crosstalk) {
                    fireNote(lose, pl, now);
                } else {
                    // Bleed: remember it as if the loser had been hit that hard so it stays quiet
                    pad[lose].peak = max(pl, (int)((int32_t)pw * global.crosstalk / 100));
#if DEBUG_LOG
                    Serial.printf("SUPPRESS pad=%d peak=%d (winner pad=%d peak=%d xtalk=%d%% thr=%d)\n", lose, pl, win, pw, global.crosstalk, inputs[lose].threshold);
#endif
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
        if (pad[i].flashActive && (int32_t)(now - pad[i].noteOffAt) >= 0) {
            if (pad[i].noteHeld) MIDI.sendNoteOff(pad[i].curNote, 0, pad[i].curChannel);
            pad[i].noteHeld = false;
            pad[i].flashActive = false;
            neopixelWrite(RGB_PIN, global.idleR, global.idleG, global.idleB);
        }
    }

    if (metering && (uint32_t)(millis() - meterLastReport) >= 50) {
        byte report[27];
        int pos = 0;
        report[pos++] = 0xF0; report[pos++] = 0x7D; report[pos++] = 0x06;
        for (int i = 0; i < 10; i++) {
            report[pos++] = (meterPeaks[i] >> 7) & 0x7F;
            report[pos++] = meterPeaks[i] & 0x7F;
            meterPeaks[i] = 0;
        }
        report[pos++] = (meterHits >> 7) & 0x7F;
        report[pos++] = meterHits & 0x7F;
        report[pos++] = global.rimSwitch && inputs[1].enabled ? meterRingClass : 0;
        report[pos++] = 0xF7;
        meterHits = 0;
        meterLastReport = millis();
        usb_midi.write(report, pos);
    }
}
