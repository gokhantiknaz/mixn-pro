#pragma once
#include <stddef.h>
#include <stdint.h>

#include "model/record.h"

namespace mixn {

// Olcum kayitlarinin kalici deposu. LittleFS uzerinde /records.csv.
// RAM'de eskiden->yeniye sirali sabit dizi; kapasiteyi asinca en eski duser
// (dosya da yeniden yazilir).
class TestStore {
   public:
    // RAM'de tutulan kayit sayisi. Dosya daha fazlasini saklar; RAM gorunumu
    // en yeni kCapacity kayittir. ~5 parametre x haftada 1-2 olcum -> yillarca yeter.
    static constexpr size_t kCapacity = 300;

    bool begin();
    bool add(ParamType type, float value, const char* note, int64_t ts);
    bool removeById(uint32_t id);
    void clear();

    size_t count() const { return count_; }
    size_t countOfType(ParamType type) const;
    uint32_t nextId() const { return nextId_; }

    // false ise kayitlar sadece RAM'de (LittleFS mount edilemedi).
    bool persistent() const { return ready_; }

    // index 0 = en yeni kayit.
    bool getRecent(size_t index, Record& out) const;

    // Verilen tipin son maxN kaydini eskiden->yeniye out[] icine yazar.
    // Dondurulen: yazilan kayit sayisi.
    size_t recentOfType(ParamType type, Record* out, size_t maxN) const;

   private:
    bool persistAll() const;
    bool appendLine(const Record& r) const;

    Record recs_[kCapacity];  // eskiden -> yeniye
    size_t count_ = 0;
    uint32_t nextId_ = 1;
    bool ready_ = false;
};

}  // namespace mixn
