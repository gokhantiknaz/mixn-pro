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

## Acik konular

- Ilk kart testinde dogrulanacaklar listesi: CLAUDE.md "Durum".
- LittleFS bolum boyutu (su an `default_16MB.csv`).
