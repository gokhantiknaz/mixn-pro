#pragma once
// uisim: ESP32 Preferences (NVS) taklidi - bellekte, oturum boyunca.
#include <stdint.h>

#include <map>
#include <string>

class Preferences {
   public:
    bool begin(const char* ns, bool /*readOnly*/ = false) {
        ns_ = ns;
        return true;
    }
    void end() {}

    bool isKey(const char* k) { return store().count(key(k)) > 0; }
    bool remove(const char* k) { return store().erase(key(k)) > 0; }

    int8_t getChar(const char* k, int8_t d = 0) { return static_cast<int8_t>(get(k, d)); }
    uint8_t getUChar(const char* k, uint8_t d = 0) { return static_cast<uint8_t>(get(k, d)); }
    uint16_t getUShort(const char* k, uint16_t d = 0) { return static_cast<uint16_t>(get(k, d)); }
    uint32_t getULong(const char* k, uint32_t d = 0) { return static_cast<uint32_t>(get(k, d)); }
    float getFloat(const char* k, float d = 0) { return static_cast<float>(get(k, d)); }

    size_t putChar(const char* k, int8_t v) { return put(k, v); }
    size_t putUChar(const char* k, uint8_t v) { return put(k, v); }
    size_t putUShort(const char* k, uint16_t v) { return put(k, v); }
    size_t putULong(const char* k, uint32_t v) { return put(k, v); }
    size_t putFloat(const char* k, float v) { return put(k, v); }

   private:
    static std::map<std::string, double>& store() {
        static std::map<std::string, double> m;
        return m;
    }
    std::string key(const char* k) const { return ns_ + "/" + k; }
    double get(const char* k, double d) {
        auto it = store().find(key(k));
        return it == store().end() ? d : it->second;
    }
    size_t put(const char* k, double v) {
        store()[key(k)] = v;
        return 1;
    }
    std::string ns_;
};
