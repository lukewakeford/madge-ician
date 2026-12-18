#pragma once
#include <vector>
#include "Arduino.h"
struct Adafruit_USBD_MIDI {
    std::vector<std::vector<byte>> messages;
    void write(byte* data, int size) { messages.emplace_back(data, data + size); }
};
inline struct {
    void setManufacturerDescriptor(const char*) {}
    void setProductDescriptor(const char*) {}
} TinyUSBDevice;
