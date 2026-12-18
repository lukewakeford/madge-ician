#pragma once
#include <map>
#include <string>
#include <vector>
struct Preferences {
    std::map<std::string, std::vector<byte>> data;
    void begin(const char*, bool) {}
    void end() {}
    bool isKey(const char* key) { return data.count(key); }
    size_t getBytesLength(const char* key) { return data[key].size(); }
    size_t getBytes(const char* key, void* out, size_t size) {
        const auto& bytes = data[key];
        if (size < bytes.size()) return 0;
        if (!bytes.empty()) std::memcpy(out, bytes.data(), bytes.size());
        return bytes.size();
    }
    size_t putBytes(const char* key, const void* value, size_t size) {
        const auto* bytes = static_cast<const byte*>(value);
        data[key] = std::vector<byte>(bytes, bytes + size);
        return size;
    }
};
