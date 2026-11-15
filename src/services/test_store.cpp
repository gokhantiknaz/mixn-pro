#include "services/test_store.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <string.h>

namespace mixn {

namespace {
constexpr const char* kPath = "/records.csv";

// Dosyadan tek satir okur (newline haric). false = dosya bitti.
bool readLine(File& f, char* buf, size_t cap) {
    size_t n = 0;
    bool any = false;
    while (f.available()) {
        int c = f.read();
        any = true;
        if (c == '\n') break;
        if (c == '\r') continue;
        if (n < cap - 1) buf[n++] = static_cast<char>(c);
    }
    buf[n] = '\0';
    return any;
}
}  // namespace

bool TestStore::begin() {
    count_ = 0;
    fileLines_ = 0;
    nextId_ = 1;
    ready_ = false;

    if (LittleFS.begin(false)) {
        ready_ = true;
    } else if (LittleFS.begin(true)) {  // ilk kullanim: formatla
        Serial.println("[store] LittleFS formatlandi");
        ready_ = true;
    } else {
        Serial.println("[store] LittleFS YOK - kayitlar sadece bu oturumda (RAM)");
        return false;
    }

    File f = LittleFS.open(kPath, "r");
    if (!f) return true;  // dosya yok - bos depo

    char line[128];
    Record r;
    while (readLine(f, line, sizeof(line))) {
        if (line[0] == '\0') continue;
        if (!Record::fromCsv(line, r)) continue;
        ++fileLines_;

        if (count_ == kCapacity) {
            memmove(&recs_[0], &recs_[1], sizeof(Record) * (kCapacity - 1));
            --count_;
        }
        recs_[count_++] = r;
        if (r.id >= nextId_) nextId_ = r.id + 1;
    }
    f.close();

    Serial.printf("[store] %u kayit yuklendi, sonraki id=%u\n",
                  static_cast<unsigned>(count_), nextId_);
    return true;
}

bool TestStore::add(ParamType type, float value, int64_t ts) {
    Record r;
    r.id = nextId_++;
    r.ts = (ts > 0 && ts <= 0xFFFFFFFFLL) ? static_cast<uint32_t>(ts) : 0;
    r.type = type;
    r.value = value;

    // dolu: en eski kaydi at (halka)
    if (count_ == kCapacity) {
        memmove(&recs_[0], &recs_[1], sizeof(Record) * (kCapacity - 1));
        --count_;
    }
    recs_[count_++] = r;

    if (!ready_) return false;  // RAM'de tutuldu, diske yazilamadi
    // dosya sinira geldiyse en yeni kCapacity kayitla yeniden yaz, yoksa sona ekle
    if (fileLines_ >= kCapacity + kCompactSlack) return persistAll();
    return appendLine(r);
}

bool TestStore::removeById(uint32_t id) {
    for (size_t i = 0; i < count_; ++i) {
        if (recs_[i].id != id) continue;
        memmove(&recs_[i], &recs_[i + 1], sizeof(Record) * (count_ - i - 1));
        --count_;
        return persistAll();
    }
    return false;
}

void TestStore::clear() {
    count_ = 0;
    fileLines_ = 0;
    nextId_ = 1;
    if (ready_) LittleFS.remove(kPath);
}

size_t TestStore::countOfType(ParamType type) const {
    size_t n = 0;
    for (size_t i = 0; i < count_; ++i)
        if (recs_[i].type == type) ++n;
    return n;
}

bool TestStore::getRecent(size_t index, Record& out) const {
    if (index >= count_) return false;
    out = recs_[count_ - 1 - index];
    return true;
}

size_t TestStore::recentOfType(ParamType type, Record* out, size_t maxN) const {
    if (!out || maxN == 0) return 0;
    // sondan basa tara, en fazla maxN topla, sonra ters cevir (eskiden->yeniye)
    size_t n = 0;
    for (size_t i = count_; i > 0 && n < maxN; --i) {
        if (recs_[i - 1].type == type) out[n++] = recs_[i - 1];
    }
    for (size_t a = 0, b = n; a + 1 < b; ++a, --b) {
        Record tmp = out[a];
        out[a] = out[b - 1];
        out[b - 1] = tmp;
    }
    return n;
}

bool TestStore::persistAll() {
    if (!ready_) return false;
    File f = LittleFS.open(kPath, "w");
    if (!f) return false;
    char line[128];
    for (size_t i = 0; i < count_; ++i) {
        int n = recs_[i].toCsv(line, sizeof(line));
        if (n > 0) {
            f.write(reinterpret_cast<const uint8_t*>(line), n);
            f.write('\n');
        }
    }
    f.close();
    fileLines_ = count_;
    return true;
}

bool TestStore::appendLine(const Record& r) {
    if (!ready_) return false;
    File f = LittleFS.open(kPath, "a");
    if (!f) return false;
    char line[128];
    int n = r.toCsv(line, sizeof(line));
    if (n > 0) {
        f.write(reinterpret_cast<const uint8_t*>(line), n);
        f.write('\n');
    }
    f.close();
    if (n > 0) ++fileLines_;
    return n > 0;
}

}  // namespace mixn
