# MixN Pro - Karar Kaydi

Tarih formati: GG.AA.YYYY. Onceki kararlar (v1): `../mixn/docs/decisions.md`.

| # | Konu | Karar | Tarih |
|---|------|-------|-------|
| P1 | Kart | ~~Guition JC4827W543C (4.3" 480x272 NV3041A)~~ -> P5 ile degisti. | 02.11.2026 |
| P2 | Kapsam | Renk okuyucu YOK (MixN Ultra'da). Olcum girisi elle. Tek dis kontrol: karistirici motor. | 02.11.2026 |
| P3 | UI | ~~LVGL 9, yatay 480x272~~ -> P6 ile degisti. | 02.11.2026 |
| P4 | RTC | ~~Harici DS3231~~ -> P7 ile degisti. | 02.11.2026 |
| P5 | Kart | Open Nextion ONX3248G035: ESP32-S3R8 (16 MB flash, 8 MB PSRAM) + 3.5" TN 320x480 ST7796 SPI + CST826 kapasitif + PCF8574. Nextion Editor kullanilmiyor, PlatformIO/Arduino ile programlaniyor. | 02.11.2026 |
| P6 | UI | LVGL 9, **dikey 320x480**. Ekran: Arduino_GFX ST7796. | 02.11.2026 |
| P7 | RTC | Karttaki BL8563 (PCF8563 uyumlu), dahili I2C (SDA 8 / SCL 7), RTClib `RTC_PCF8563`. Harici RTC yok. | 02.11.2026 |
| P8 | Kod tabani | `../mixn/nextion-s3` (2.8" port) proje kokune tasindi, hal 3.5" karta uyarlandi. | 02.11.2026 |
| P9 | Motor pini | GPIO12 (UART1 Grove RXD), LEDC 25 kHz 8 bit, kanal 2. Yedek GPIO13. | 02.11.2026 |
| P10 | Ses | Ayri buzzer yok; karttaki I2S hoparlor amfisi (14/15/16, acma PCF8574 P0) + kucuk hoparlor. | 02.11.2026 |
| P11 | Toolchain | Resmi espressif32 platformu (Arduino core 2.0.17) + Arduino_GFX 1.4.9 sabit. pioarduino (core 3.x) harici zip oldugu icin simdilik kullanilmadi. | 02.11.2026 |
| P12 | Guc | Pille de calisir: tek 1S LiPo (~2000 mAh, korumali) + SW1 ana anahtar -> kart J14 + MT3608 (6.0 V) -> motor. Kartta boost yok, motor kart icinden beslenmez. Sema: `docs/wiring.html`. | 03.11.2026 |

| P13 | Dil | Arayuz TR / EN / DE, tek firmware + calisma aninda dil secimi (Ayarlar, ilk acilista secici). Ayri dil firmware'leri yok. Metin tablosu `src/i18n/strings.def` (X-macro, eksik dil derlenmez). | 04.11.2026 |
| P14 | Font | `lv_font_conv` (npx) ile Montserrat 14-20 px + Latin-1 + tr harfleri + LVGL ikonlari (`tools/gen_fonts.sh`). 28/42 px hazir ASCII font kaldi (sadece rakam/ikon). ASCII metin ("Gecmis") donemi bitti. | 04.11.2026 |
| P15 | Yerel bicim | tr/de ondalik virgul, en nokta (sadece gosterim; kayit/CSV hep nokta). Tarih tr/de `gg.aa.yyyy`, en `gg/aa/yyyy`. Yuzde tr `%65`, en `65%`, de `65 %`. | 04.11.2026 |
| P16 | Dozaj | Urun tabanli dozaj `../mixn` v1'den (29.09.2026) tasindi; nextion-s3'ten gelen "ml/birim" kalibrasyonu kaldirildi. `model/dosing`: KH/Ca/Mg icin 5'er hazir urun (Aquaforest, Fauna Marin, Red Sea, Tropic Marin; 100 L'de +1 birim icin ml) + parametre basina "Ozel". Ayarlar: hacim, hedef (varsayilan ideal orta), urun (NVS `tank`, `tgt0..4`, `prd0..4`, `cml0..4`; eski `dose0..4` silinir). `ml = (hedef - son olcum) x ml/100L x hacim/100`. Ana ekran ve Ayarlar -> Dozaj; Yeni Test ekrani ayni oneriyi gosterir. Gunluk sinir yok, ekranda "birkac gune bolun" notu var. 320x480'de urun secici sayfasiz. | 13.11.2026 |
| P17 | Yukleme | CH340K 921600 baud'da uzun okumada veri bozdu -> `upload_speed = 460800`. Fabrika yazilimi yedegi `backup/` (git disi). | 13.11.2026 |
| P18 | UI | Ust bar 34 -> 48 px (baslik 20 px, Ana ekranda "MixN" 28 px; saat/pil 16 px; geri butonu 44x48). Sol kenardan (x<30) saga >=70 px kaydirma = Geri (Android/iOS gibi); kaydirici uzerinde baslarsa sayilmaz, alttaki butona tiklama iptal edilir (`lv_indev_reset`). Geri gecisi saga kayarak. | 13.11.2026 |
| P19 | v1'den tasinanlar | Acilis animasyonu (girdap, 2.5 sn, dokununca atlar; dil secilmemisse sonra dil secici). Karistirici: elle Baslat 3 dk sonra kendiliginden durur, "2 dk Karistir" butonu, halkada geri sayim, son hiz NVS `stirspd`. Gecmis: "Tumu" kaldirildi, en fazla 60 satir, liste ustten acilir. Grafik: nokta degerleri (en fazla 10 nokta). Adim: Mg 5 ppm, NO3 0.1 ppm. | 13.11.2026 |
| P20 | Arka isik | GPIO6 kart icinde LCD arka isik surucusune bagli, dis konnektorde (FPC) yok -> parlaklik ayarini kaldirmak dis pin kazandirmaz, PWM kaliyor. | 13.11.2026 |
| P21 | Kayit | 1000 kayit (tum parametreler toplam), `Record` 16 bayt: not alani kaldirildi (arayuzde not girisi yoktu), ts 32 bit. Dosyaya sona eklenir, 1000+100 satiri asinca en yeni 1000 ile yeniden yazilir (../mixn v1 29.09 ile ayni). Eski notlu satirlar okunur, not yok sayilir. Ana ekran butonu "Hizli Baslangic" -> "Yeni Kayit" (v1 ile ayni). | 15.11.2026 |
| P22 | Ana ekran | Rozet satiri yerine "Son Durum" paneli: her parametre icin durum noktasi, son deger, onceki olcume gore ok, gecen sure (bugun/dun/N gun/N hafta, 60+ gun tarih), 10+ gun test yoksa amber uyari (tum parametreler), KH/Ca/Mg icin eklenecek ml ya da hedefte isareti. Satira dokununca o parametrenin grafigi. | 15.11.2026 |
| P23 | Sarj / RTC | Pil kartin IP4054'u ile J14 uzerinden sarj edilir (~300 mA); harici sarj modulu (TP4056) yok - ayni pile iki sarj devresi baglanmaz. Sarj icin SW1 acik olmali (SW1 kapali + USB = sarj yok). Harici RTC modulu yok (P7); SW1 karti tamamen kestigi icin saat J3'teki CR2032 ile korunur, pilsiz kullanimda saat son acilisa doner. Sema: `docs/wiring.html#sarj`. | 19.11.2026 |
| P24 | Pil gostergesi | Ust bardaki pil yuzdesi/ikonu ve ona bagli dusuk pil kilidi (karistirici kilidi + bip) kaldirildi: kartta guvenilir calismadi. Kod vendor 08_battery_test ile ayni (GPIO4, 1.05M/2.15M, `analogReadMilliVolts`), yazilim hatasi bulunamadi; olcum sadece terminal gerilimi (USB/sarjda IP4054 cikisini, SW1 kapaliyken pilsiz J14 ucunu okur). `hal/power.*` tezgah olcumu icin duruyor, arayuz kullanmiyor. Asiri desarj korumasi LiPo'nun kendi devresinde. | 30.11.2026 |
| P25 | Dil secici | Dil ekraninin ust bar basligi ("Dil / Language / Sprache") kaldirildi: 320 px'e sigmiyor, kayiyordu. Ekranda sadece dil butonlari; Ayarlar'dan acilinca geri oku duruyor. | 30.11.2026 |
| P26 | Dozaj girisi | Ana ekrandaki Dozaj butonu kaldirildi; dozaj ekranina tek giris Ayarlar -> Dozaj ayarlari, geri = Ayarlar. Ana ekran Son Durum panelindeki KH/Ca/Mg "+ml" bilgisi (P22) duruyor. | 30.11.2026 |
| P27 | WiFi + AquaWiz | Pro'nun tanimi genisledi (kullanici onayi): Ultra'daki WiFi + AquaWiz bulut okuma Pro'ya da geldi; Ultra'dan farki renk okuyucu (ve Ultra'nin sonraki ek ozellikleri) kalir. Kod Ultra'dan aynen: `src/net/` (WiFi + NTP, AquaWiz HTTPS istemcisi, ayri FreeRTOS gorevi), `model/aquawiz` (+ native test), Ultra kararlari U8, U11, U12, U15, U18 burada da gecerli (AquaWiz salt okunur, kendiliginden yeniden giris yok, olcumler kayit deposuna yazilmaz, dozaj sadece elle girilen KH ile). NTP saati BL8563'e yazilir. Ekran uykusu ayari da geldi (Ultra U16: 1/5/10/30 dk, 1/2/8 sa, Kapali, Diger; "AquaWiz ekraninda acik kalsin"; NVS `sleepmin`, `awawake`). 16 MB flash -> yer sorunu yok. `LV_MEM_SIZE` 40 -> 64 KB. | 03.12.2026 |
| P28 | Dikey AquaWiz arayuzu | Taslak (iki secenekten A'lar secildi). Ana ekran: Ana Panel / Ayarlar sekmeleri kalkti, Ayarlar ust bardaki disli (Ultra gibi); AquaWiz hesabi varsa sekmelerin yerine 32 px AquaWiz seridi (KH hedefe gore renkli, pH, gecen sure; dokununca pano), Son Durum satirlari 31 px; hesap yoksa satirlar 38 px. AquaWiz panosu tek gorunum: ustte KH ve pH gostergeleri yan yana (136 px halka, deger 28 px - 42 px sigmiyor; altinda 24 saat araligi + hedef / pH(O)), ortada 24 saat grafigi, altta Bugun (dokununca Gunluk doz) / Kalan / pH probu kutucuklari, en altta durum + son olcum. Ultra'nin gorunum degistirme ikonu ve `awview` ayari Pro'da yok. AquaWiz ayarlari, Gunluk doz, WiFi tek sutun. Metin klavyesi 5 sira (rakamlar her modda ustte, ~28 x 44 px tus), Tamam/Iptal klavyenin ustunde. Ayarlar'a Ekran uykusu, WiFi (ag adi) ve AquaWiz (durum) satirlari. Ust barda WiFi ikonu (bagli yesil, baglaniyor mavi, degilse gri - Ultra ile ayni). Dogrulama: `uisim` env (Ultra'dan, 320x480 PNG). | 03.12.2026 |

## Acik konular

- Ilk kart testinde dogrulanacaklar listesi: CLAUDE.md "Durum".
- LittleFS bolum boyutu (su an `default_16MB.csv`).
- Almanca ceviri anadili Almanca biri tarafindan okunmali (akvaryum terimleri).
- EN tarih bicimi: `gg/aa/yyyy` secildi; ABD pazari hedeflenirse `aa/gg` tartisilmali.
- WiFi / AquaWiz kartta dogrulanmadi (P27): kutu icinde WiFi sinyali olculmeli (Ultra'da -86 dBm'de
  koptu, -70'ten iyi olmali); saat dilimi sabit Turkiye (`net/wifi.cpp` `kTz`, Ultra ile ayni acik konu).
- Metin klavyesi tuslari ~4,3 mm genis (P28): kartta parmakla denenmeli.
- `../mixn-ultra`: model `ParamInfo::name` ve `statusLabel()` kaldirildi, `Settings`'e dil eklendi -
  ayni i18n yapisi oraya da tasinmali. Dozaj (P16) da: `model/dosing` + Settings dozaj alanlari.
  P19 karistirici otomatik durma / `stirspd`, P21 16 baytlik `Record` + 1000 kayit da.
- Urun tablosundaki ml degerleri etiketlerden; urun formulu degisirse guncellenmeli. Urun
  indeksi NVS'te saklandigi icin tabloya yeni urun **sona** eklenmeli (sira degisirse secim kayar).
