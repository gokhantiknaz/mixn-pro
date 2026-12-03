#pragma once
// uisim: LittleFS taklidi - dosya sistemi yok, TestStore RAM modunda calisir.
#include <stddef.h>
#include <stdint.h>

class File {
   public:
    explicit operator bool() const { return false; }
    int available() { return 0; }
    int read() { return -1; }
    size_t write(const uint8_t*, size_t n) { return n; }
    size_t write(uint8_t) { return 1; }
    void close() {}
};

struct SimLittleFS {
    bool begin(bool = false) { return false; }
    File open(const char*, const char*) { return File(); }
    bool remove(const char*) { return true; }
};
extern SimLittleFS LittleFS;
