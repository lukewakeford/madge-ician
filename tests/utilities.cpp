#include <cassert>
#include <iostream>
#include "../firmware/madge-ician/madge-ician.ino"
#include "../firmware/madge-ician/storage.cpp"

static void resetRuntime() {
    for (auto& p : pad) p = {};
    for (auto& u : utilities) u = {};
    for (int i = 0; i < UTILITY_ZONES; i++) resetUtilityToggle(i);
    ringLeftAt = ringRightAt = 0;
    ringPrevCls = 0;
    global.midiChannel = 1;
    global.rimSwitch = 1;
    inputs[0].enabled = inputs[1].enabled = true;
    fakeMicros = 100000;
    analogValues[1] = 0;
    analogValues[2] = 4095;
    MIDI.messages.clear();
}

static void expectMessage(size_t index, int type, int number, int value, int channel) {
    const std::array<int, 4> expected = {type, number, value, channel};
    assert(MIDI.messages.at(index) == expected);
}

int main() {
    resetRuntime();
    loadAllConfigs();
    fireNote(0, VEL_CEILING, fakeMicros);
    assert(MIDI.messages.size() == 1);
    expectMessage(0, 0x90, 60, 127, 1);
    fakeMicros += NOTE_GATE_MS * 1000;
    loop();
    expectMessage(1, 0x80, 60, 0, 1);

    resetRuntime();
    utilities[0] = {CC_FIXED, 10, 64, 127, 0, 0};
    fireNote(0, 500, fakeMicros);
    assert(MIDI.messages.size() == 1);
    expectMessage(0, 0xB0, 64, 127, 10);
    assert(lastColor[0] == inputs[0].r);
    fakeMicros += NOTE_GATE_MS * 1000;
    loop();
    assert(MIDI.messages.size() == 1 && !pad[0].flashActive);
    assert(lastColor[0] == global.idleR);

    resetRuntime();
    fireNote(0, VEL_CEILING, fakeMicros);
    utilities[0] = {CC_FIXED, 2, 1, 50, 0, 0};
    fireNote(0, 500, fakeMicros);
    assert(MIDI.messages.size() == 3);
    expectMessage(1, 0x80, 60, 0, 1);
    expectMessage(2, 0xB0, 1, 50, 2);

    resetRuntime();
    utilities[0] = {CC_VELOCITY, 0, 11, 0, 0, 1};
    global.midiChannel = 16;
    fireNote(0, VEL_CEILING, fakeMicros);
    expectMessage(0, 0x90, 60, 127, 16);
    expectMessage(1, 0xB0, 11, 127, 16);
    global.midiChannel = 2;
    fakeMicros += NOTE_GATE_MS * 1000;
    loop();
    expectMessage(2, 0x80, 60, 0, 16);
    MIDI.messages.clear();
    fireNote(0, inputs[0].threshold + 1, fakeMicros);
    assert(MIDI.messages[1][2] == MIDI.messages[0][2] && MIDI.messages[1][2] == 1);

    resetRuntime();
    utilities[1] = {CC_TOGGLE, 3, 80, 100, 20, 0};
    utilities[10] = {PROGRAM_CHANGE, 4, 127, 0, 0, 0};
    utilities[0] = {CC_FIXED, 5, 1, 5, 0, 0};
    ringLeftAt = fakeMicros;
    fireNote(0, 500, fakeMicros);
    fireNote(0, 500, fakeMicros);
    expectMessage(0, 0xB0, 80, 100, 3);
    expectMessage(1, 0xB0, 80, 20, 3);
    ringLeftAt = 0; ringRightAt = fakeMicros;
    fireNote(0, 500, fakeMicros);
    expectMessage(2, 0xC0, 127, 0, 4);
    ringRightAt = 0;
    fireNote(0, 500, fakeMicros);
    expectMessage(3, 0xB0, 1, 5, 5);
    resetUtilityToggle(1);
    ringLeftAt = fakeMicros;
    fireNote(0, 500, fakeMicros);
    expectMessage(4, 0xB0, 80, 100, 3);
    inputs[1].enabled = false;
    fireNote(0, 500, fakeMicros);
    expectMessage(5, 0xB0, 1, 5, 5);

    resetRuntime();
    inputs[2].enabled = true;
    utilities[2] = {CC_FIXED, 2, 7, 42, 0, 0};
    analogValues[3] = 200;
    loop();
    fakeMicros += 10000; loop();
    assert(MIDI.messages.empty());
    analogValues[3] = 1000;
    loop();
    fakeMicros += 10000; loop();
    expectMessage(0, 0xB0, 7, 42, 2);
    fakeMicros += 10000; loop();
    assert(MIDI.messages.size() == 1); // masked vibration sends no extra utility
    inputs[2].enabled = false;
    fakeMicros += 10000; loop();
    assert(MIDI.messages.size() == 1);
    analogValues[3] = 0;

    resetRuntime();
    byte update[] = {240, 125, 7, 10, CC_TOGGLE, 16, 127, 100, 20, 0, 247};
    handleSysEx(update, sizeof(update));
    assert(utilities[10].mode == CC_TOGGLE && utilities[10].noteEnabled == 0);
    const UtilityConfig expected = utilities[10];
    for (auto [index, invalid] : {std::pair<int, int>{3, 11}, {4, 5}, {5, 17}, {6, 128}, {7, 128}, {8, 128}, {9, 2}, {10, 0}}) {
        byte old = update[index];
        update[index] = invalid;
        handleSysEx(update, sizeof(update));
        assert(std::memcmp(&utilities[10], &expected, sizeof(expected)) == 0);
        update[index] = old;
    }
    handleSysEx(update, 3);
    sendUtility(10, 50); sendUtility(10, 60);
    handleSysEx(update, sizeof(update));
    sendUtility(10, 70);
    expectMessage(2, 0xB0, 127, 100, 16);
    saveAllConfigs();
    utilities[10] = {};
    loadAllConfigs();
    assert(utilities[10].mode == CC_TOGGLE && utilities[10].noteEnabled == 0);
    sendFullStateToWeb();
    const auto& dump = usb_midi.messages.back();
    assert(dump.size() == 70 && dump[2] == 8 && dump[69] == 247);
    assert(dump[63] == CC_TOGGLE && dump[64] == 16 && dump[68] == 0);
    std::cout << "Utility trigger, persistence and protocol tests passed\n";
}
