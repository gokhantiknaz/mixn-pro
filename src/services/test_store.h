#pragma once
#include <stddef.h>
#include <stdint.h>

#include "model/record.h"

namespace mixn {

// Olcum kayitlarinin kalici deposu. LittleFS uzerinde /records.csv.
// RAM'de eskiden->yeniye sirali sabit dizi (halka mantigi): kapasite doluyken
// yeni kayit eklenince en eski kayit silinir.
class TestStore {
   public:
    // Tum parametreler icin toplam kayit sayisi (1000 x 16 bayt = 16 KB RAM).
    // ~5 parametre x haftada 1-2 olcum -> 2-4 yil.
    static constexpr size_t kCapacity = 1000;

    // Dosya her eklemede yeniden yazilmasin diye kCapacity + kCompactSlack
    // satira kadar sona eklenir; asilinca en yeni kCapacity kayitla yeniden yazilir.
    // Acilista zaten sadece en yeni kCapacity kayit yuklenir.
    static constexpr size_t kCompactSlack = 100;

    bool begin();
    bool add(ParamType type, float value, int64_t ts);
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
    bool persistAll();
    bool appendLine(const Record& r);

    Record recs_[kCapacity];  // eskiden -> yeniye
    size_t count_ = 0;
    size_t fileLines_ = 0;  // dosyadaki kayit satiri sayisi
    uint32_t nextId_ = 1;
    bool ready_ = false;
};

}  // namespace mixn
