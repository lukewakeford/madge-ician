#pragma once
#include <array>
#include <vector>
namespace MIDI_NAMESPACE {
template <typename Transport> struct MidiInterface {
    std::vector<std::array<int, 4>> messages;
    void setHandleSystemExclusive(void (*)(byte*, unsigned)) {}
    void setHandleNoteOn(void (*)(byte, byte, byte)) {}
    void begin(int) {}
    void read() {}
    void sendNoteOn(int note, int velocity, int channel) { messages.push_back({0x90, note, velocity, channel}); }
    void sendNoteOff(int note, int velocity, int channel) { messages.push_back({0x80, note, velocity, channel}); }
    void sendControlChange(int number, int value, int channel) { messages.push_back({0xB0, number, value, channel}); }
    void sendProgramChange(int number, int channel) { messages.push_back({0xC0, number, 0, channel}); }
};
}
#define MIDI_CREATE_INSTANCE(type, transport, name) MIDI_NAMESPACE::MidiInterface<type> name
#define MIDI_CHANNEL_OMNI 0
