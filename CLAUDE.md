# MixN Pro

Dokunmatik ekranlı mini manyetik karıştırıcı + akvaryum suyu test kayıt cihazı.
Kullanıcı KH/Ca/Mg/NO3/PO4 damla testlerini yapar, sonucu ekrandan **elle** girer; cihaz
geçmişi, trend grafiğini ve dozaj önerisini gösterir. 03.12.2026'dan beri WiFi ile AquaWiz
bulutundan KH/pH da okur (salt okunur, P27). **Renk okuyucu YOK** — o MixN Ultra'da.
Kontrol edilen tek dış donanım: karıştırıcı motoru (aç/kapa, PWM).

## Durum

02.11.2026: Kod `../mixn/nextion-s3` (2.8" port) kopyasından köke taşındı ve `src/hal`
3.5" ONX3248G035'e uyarlandı. `pio run -e nextion_s3` derleniyor, native testler geçiyor.
13.11.2026: Kart geldi, ilk yükleme yapıldı (COM7, CH340K). Ekran yönü/renk, dokunmatik,
tr/de harfler, RTC doğrulandı (1, 2, 7, 9). Hoparlör, pil ve motor henüz bağlı değil.
Açılış animasyonu, 48 px üst bar, kenardan kaydırarak geri, karıştırıcı geri sayımı kartta
doğrulandı.

İlk açılışta kartta doğrulanacaklar:
1. Ekran görüntüsü düzgün mü (yön, renk/BGR, ayna). Rotation 0 = vendor varsayılanı.
2. Dokunmatik koordinatları ekranla hizalı mı; CST826 `begin()` logu.
3. (30.11.2026: pil göstergesi arayüzden kaldırıldı, P24 — 3–5 sadece tezgâh ölçümü için.)
   Pil gerilimi multimetreyle karşılaştır (`power.cpp` `kDivider` ≈1.488).
4. Şarj göstergesi (PCF8574 P2) USB takılı/çekili iken doğru mu (şemaya göre HIGH = şarj).
5. Pil takılı değilken pil göstergesi ne gösteriyor (şarj çıkışı ~4.2 V → %100 görünebilir).
6. Hoparlörden bip (I2S + amfi P0), açılışta "pat" sesi var mı.
7. RTC (BL8563) okunuyor mu; pil takılıyken saat korunuyor mu.
8. Motor IO12 PWM: açılışta motor kıpırdamamalı. J7 uç sırası ve motor devresi:
   `docs/wiring.html` (bölüm 05 doğrulama, sonda ilk çalıştırma sırası).
9. İlk açılışta dil seçici geliyor mu; ğ/ş/ı/İ/ä/ö/ü/ß düzgün çiziliyor mu; Almanca
   başlık/butonlar taşıyor mu (özellikle Ana Panel sekmeleri, karıştırıcı çalışırken başlık).

03.12.2026: Ultra'dan WiFi + AquaWiz + ekran uykusu taşındı, dikey yerleşim (P27, P28).
`uisim` ile PC'de çizildi; **kartta henüz denenmedi** (WiFi sinyali, TLS, klavye tuş boyu).

## Donanım: Open Nextion ONX3248G035 (3.5" Genius serisi)

ESP32-S3R8 (16 MB flash, 8 MB OPI PSRAM), 3.5" **TN** 320x480, ST7796 (SPI), CST826
kapasitif dokunmatik, PCF8574 IO genişletici, BL8563 RTC (+ pil soketi MX1.25 3 V),
LiPo soketi + şarj, microSD, I2S hoparlör amfisi (MX1.25, ≤2 W), PDM mikrofon, kamera FPC.
USB-C 5 V/1 A, USB-seri çip CH340K (**USB OTG yok**). Boyut 145 x 102 x 32 mm.
Nextion Editor kullanılmıyor — düz ESP32-S3 olarak PlatformIO/Arduino ile programlanır.

Kaynak: github.com/OpenNextion/OpenNextion-SKU-ONX3248G035
(`Example Programs/ESP-Arduino/*/BoardConfig.h`, şema `Schematic & Layout`),
open-nextion-app-store.nextion.tech/devices/onx3248g035/

### Kart içi pinler (resmi örnek kod BoardConfig.h)

| Blok | Pin |
|---|---|
| LCD SPI (ST7796) | SCLK 5, MOSI 1, DC 3, CS 2, MISO yok · reset = PCF8574 P6 |
| Arka ışık (PWM) | 6 — kart içi, dış konnektörde yok (parlaklığı kaldırmak pin kazandırmaz) |
| I2C (tek hat, paylaşımlı) | SDA 8, SCL 7 |
| CST826 dokunmatik | I2C 0x15 |
| PCF8574 IO genişletici | I2C 0x38 |
| BL8563 RTC (PCF8563 uyumlu) | aynı I2C hattı · RTC_INT = PCF8574 P1 |
| Pil ADC | GPIO4, bölücü: vendor kodu 1.05M/2.15M (≈1.488), şema V1.2 1M/2.2M (≈1.455) — kodda vendor değeri |
| microSD (SDMMC 1-bit) | CLK 11, CMD 10, D0 9 · CS = PCF8574 P7 |
| Hoparlör I2S | BCLK 14, DATA 15, LRCLK 16 · amfi kontrol = PCF8574 P0 |
| PDM mikrofon | CLK 19, DATA 20 |
| Kamera | XCLK 38, VSYNC 17, HREF 18, PCLK 41, D 21/39/40/42/46/48/47/45 · PWDN = PCF8574 P3 |
| UART0 | TX 43, RX 44 (USB-seri ile ortak, aynı anda kullanılamaz) |
| UART1 (Grove) | TX 13, RX 12 |

PCF8574 bitleri: P0 I2S_CTRL, P1 RTC_INT, P2 CHG_N (şarj durumu, HIGH = şarj ediyor —
IP4054 CHRG bir N-MOSFET ile terslenmiş), P3 CAM_PWDN,
P6 LCD_RST, P7 SDCS. Byte bazlı yazılır → bir biti değiştirirken diğerlerini koru
(önbellekli durum byte'ı kullan); varsayılan hepsi HIGH.

### Dış konnektör (FPC-24P): 14 IO

12, 13, 17, 18, 19, 20, 21, 38, 39, 40, 42, 45, 47, 48 — UART1, mikrofon ve kamerayla
ortak. Kamera ve mikrofon kullanılmadığı için bu pinler serbest sayılır.
- **Motor PWM: IO12** (UART1 Grove soketi RXD, başka işlevle çakışmaz). Yedek: IO13.
- Kaçın: 45/46 (strapping), 19/20 (mikrofon), 14–16 (hoparlör), 9–11 (SD), 1–8 (LCD/I2C).

### Bilinen tuzaklar

- TN panel: yandan bakışta renk bozulur. Arayüz **dikey 320x480**.
- Ekran yönü vendor örneğinde SWAP_XY=false, MIRROR_X=true, MIRROR_Y=false → Arduino_GFX
  rotation 0. Dokunmatik koordinatları bu yönde LVGL ile hizalı.
- Adafruit_CST8XX `begin()` CST826'nın ID'sini tanımayabilir; vendor örneği yine de okumaya
  devam ediyor.
- LCD reset GPIO değil, PCF8574 üzerinden: önce `Wire.begin`, sonra expander reset, sonra
  `gfx->begin`.
- Seri port CH340K üzerinden (sürücü gerekebilir). UART0 ile ortak.
- 16 MB flash → OTA için yer var (Faz 2'de değerlendirilebilir).
- Mekanik: montaj delikleri dişsiz, USB-C girintili (kullanıcı yorumu, kutu tasarımında dikkat).

### Kartın güç yolu (şema V1.2)

- **Boost yok.** USB VBUS → B5819 diyot → VOUT; pil (J14, MX1.25) → KF2301 P-MOSFET → VOUT
  (USB varken pil ayrılır). VOUT → kart anahtarı S3 → VSYS → LC2201 buck → 3.3 V.
  Pille çalışırken kartta 5 V yok; VSYS = pil gerilimi, sadece FPC'den çıkar → motor
  kartın içinden beslenemez.
- Şarj: IP4054 lineer, ~300 mA (R52 3.3 kΩ). RTC yedek pili (J3) BAT54C diyotla → **şarj
  edilmez**, CR pil kullan.
- UART0 soketi J6 (XH2.54-4P) 5V ucu diyotla VBUS'a bağlı → klasik Nextion gibi 5 V girişi.
- Hoparlör amfisi NS4168 (VSYS'ten beslenir).

### Dış devre: motor (`docs/wiring.html`)

1S LiPo (~2000 mAh, korumalı) → SW1 ana anahtar → (a) kart J14 BAT, (b) MT3608 → 6.0 V →
RF-500 motor, IRLZ44N low-side + 1N5822 flyback + 220 Ω gate + 10 kΩ pull-down. PWM: J7
Grove soketi RX ucu (GPIO12). Kartın S3 anahtarı hep açık; motor akımı kart soketlerinden
geçmez, yıldız toprak BT1 (−).

## Yazılım

- PlatformIO resmi `espressif32` platformu → Arduino-ESP32 **core 2.0.17**. UI = LVGL 9.
  Ekran: Arduino_GFX **1.4.9'a sabit** (1.5+ core 3.x ister) — `Arduino_HWSPI` + `Arduino_ST7796`.
  LEDC çağrıları `src/hal/pwm.h` üzerinden (core 2.x/3.x uyumlu); doğrudan `ledcAttach` yazma.
  Core 3.x için pioarduino platformu gerekir (harici zip — kullanıcı onayıyla).
- Katmanlar `src/{hal,model,services,i18n,ui}`; `model` ve `i18n` Arduino'dan bağımsız (native test).
- PCF8574'e sadece `src/hal/expander.*` üzerinden yaz (önbellekli byte); I2C erişimi yalnızca
  ana döngü thread'inden. Bip sesi `hal/buzzer.cpp`: I2S legacy driver + ayrı FreeRTOS görevi.
- Env: `nextion_s3` (kart), `native` (model + i18n + aquawiz birim testleri), `uisim` (ekranları
  PC'de çizip 320x480 PNG kaydeder: `pio run -e uisim && .pio/build/uisim/program.exe <klasör>`,
  `--live` ile pencerede fareyle). hal/ ve net/ `tools/uisim/` altında taklit edilir.
- Kayıt: dahili flash, LittleFS, en fazla 1000 kayıt (doluysa en eskisi silinir), notsuz 16 baytlık `Record`. Bağlantı (Faz 2): BLE GATT, protokol
  `../mixn/mobile/src/ble/protocol.ts`.
- Ağ (P27, kod Ultra'dan): `src/net/` — WiFi + NTP (`wifi.cpp`), AquaWiz bulut istemcisi
  (`aquawiz.cpp`, HTTPS ayrı FreeRTOS görevinde; arayüz `net::awSnapshot()` kopyası okur).
  Ayrıştırma `model/aquawiz` (native test). AquaWiz salt okunur; ölçümler kayıt deposuna
  yazılmaz, dozaj hesabına girmez (Ultra U18). Kendiliğinden yeniden giriş yok (Ultra U11).
  `net/`, `model/aquawiz`, `textinput.cpp` Ultra ile ortak — düzeltmeleri iki projeye taşı.
- **Dil: TR / EN / DE**, tek firmware, Ayarlar → Dil (NVS `lang`). İlk açılışta dil seçici;
  seçilmemişse varsayılan `-D MIXN_DEFAULT_LANG=<0 tr|1 en|2 de>` (yoksa tr).
  - Arayüzde **sabit metin yazma**: her metin `src/i18n/strings.def`'e
    (`MIXN_STR(KIMLIK, "tr", "en", "de")`), kodda `tr(Str::KIMLIK)`. Yer tutucular
    üç dilde aynı sırada olmalı; `test/test_i18n` boş metin, yer tutucu ve fontta olmayan
    karakteri yakalar.
  - Model dil bilmez: parametre/durum adları `i18n::paramName()` / `statusName()`.
  - Sayı gösterimi `ui::displayValue()` (tr/de virgül, en nokta); dahili/kayıt hep `.`.
    Tarih `ui::formatTs()` (tr/de 24.08.2026, en 24/08/2026), yüzde `ui::formatPercent()`.
  - Fontlar: 14/16/18/20 px `mixn_font_*` (`tools/gen_fonts.sh`, Montserrat + tr/de harfleri
    + LVGL ikonları, `npx lv_font_conv@1.5.3`). 28/42 px LVGL'in ASCII fontu — sadece
    rakam/birim/ikon. Yeni karakter gerekirse betikteki aralığa **ve** testteki `inFont`'a ekle.
  - 320 px genişlik: Almanca ~%30 uzun; başlık sığmazsa "…" ile kısalır (`makeScreen`).
- Ekran iskeleti `ui::makeScreen` (üst bar `kHeaderH` 48 px; sağda WiFi ikonu + saat,
  `headerAddButton` ile ikon buton — Ana ekranda Ayarlar dişlisi). Geri: başlıktaki ok ya da sol
  kenardan sağa kaydırma (`ui.cpp` `swipeIndevCb`). Açılış animasyonu `screen_splash.cpp`.
  Ekran uykusu Ayarlar'dan (NVS `sleepmin`, AquaWiz ekranlarında açık kalabilir `awawake`).
- Dozaj: `model/dosing` hazır ürün tablosu (yeni ürün **sona** eklenir, indeks NVS'te) +
  `ui/screen_dose.cpp`. Ortak sayı girişi `ui/numpad.cpp` `openNumpad()`.
- `src/hal/keypad.*`: seri porttan LVGL tuş girişi (test için, gerçek kartta zararsız).

## Araçlar

- `pio` PATH'te değil: `~/.platformio/penv/Scripts/pio.exe`
  (`pio run -e nextion_s3`, `pio test -e native`)
- Native test derleyicisi: w64devkit `~/.local/w64devkit/`, sadece native env'de
  `tools/native_toolchain.py` ile PATH'e eklenir (global PATH'e ekleme — busybox içerir).
- Wokwi bu kartı simüle edemez → doğrulama gerçek kartta.

## Kardeş projeler

- `../mixn` — arşiv v1 (ESP32 + ILI9341) ve `nextion-s3/` (2.8" port). Değiştirme,
  sadece oku/kopyala.
- `../mixn-ultra` — Pro + AS7341 renk okuyucu, ayrı ESP32 kartı. Ortak model/services
  düzeltmeleri iki projede de uygulanmalı — birinde düzeltilen hatayı diğerine de taşı
  ya da kullanıcıya hatırlat.

## Çalışma kuralları

- Kararlar `docs/decisions.md`'ye tarihli işlenir.
- Commit mesajları kısa ama anlamlı (eski projedeki gibi "." değil).
