# PIC16F887 ile Dijital Hava İstasyonu

PIC16F887 mikrodenetleyicisi ile **sıcaklık, nem, rüzgar hızı ve rüzgar yönü** ölçen, sonuçları 16x2 LCD ekranda gösteren dijital hava istasyonu projesi.

## Ödev tanımı

- Sıcaklık ve nem ölçümü
- Rüzgar hızı ölçümü (mekanik kepçeli **anemometre**)
- Rüzgar yönü ölçümü (mekanik **rüzgar gülü**)
- Tüm değerlerin LCD ekranda gösterilmesi

LCD ekran düzeni:

```
T:23.5°C H:65.2%
R:3.4m/s Yon:KD
```

Yönler: K, KD, D, GD, G, GB, B, KB (Kuzey, Kuzeydoğu, Doğu, Güneydoğu, Güney, Güneybatı, Batı, Kuzeybatı).

## Dosyalar

| Dosya | Açıklama |
|---|---|
| [`hava_istasyonu.c`](hava_istasyonu.c) | Tam program (son, çalışan sürüm: DHT22 `fast_io` düzeltmesi ve hata kodları dahil) |
| [`lcd_test.c`](lcd_test.c) | Önce bunu yükleyin: LCD ve I2C modülünün çalıştığını gösterir, adresi (0x27 / 0x3F) kendisi bulur |
| [`BAGLANTI_VE_NOTLAR.md`](BAGLANTI_VE_NOTLAR.md) | Ayrıntılı bağlantılar, kalibrasyon ve yükleme notları |

İki dosya da tek başına derlenir (CCS C, ek kütüphane gerekmez).

## Malzeme listesi

| Malzeme | Açıklama |
|---|---|
| PIC16F887 | Ana mikrodenetleyici |
| 4 MHz kristal + 2 × 22 pF | Saat kaynağı (XT sigortası) |
| 16x2 LCD (LCD1602) | PCF8574 I2C modülü ile (HW-61, adres 0x27) |
| DHT22 (AM2302) | Sıcaklık ve nem sensörü, DATA hattına 10k pull-up |
| A3144 hall sensörü + mıknatıs | Anemometre darbe çıkışı, 10k pull-up |
| Rüzgar gülü | 8 reed anahtar + direnç merdiveni (veya basit sürümde potansiyometre) |
| 7805 | 5V regülatör (+ giriş/çıkış kondansatörleri) |
| 10k direnç | MCLR pull-up |
| 4.7k × 2 | I2C (SDA/SCL) pull-up |
| 100 nF | VDD dekuplaj kondansatörleri |
| LED + 220R | Durum LED'i (opsiyonel) |
| PICkit 3 | Programlayıcı (MPLAB IPE ile) |
| CCS C (PIC C Compiler) | Derleyici |

## Pin bağlantı tablosu

| PIC pini | İsim | Bağlantı | Not |
|---|---|---|---|
| 1 | MCLR | 10k ile +5V, PICkit 3 pin 1 | |
| 11, 32 | VDD | +5V | 100nF ile GND'ye |
| 12, 31 | VSS | GND | |
| 13 / 14 | OSC1 / OSC2 | 4 MHz kristal | her uçtan 22pF GND'ye |
| 2 | RA0 / AN0 | Rüzgar gülü direnç merdiveni | 10k ile +5V'a pull-up |
| 15 | RC0 / T1CKI | Anemometre (A3144) çıkışı | 10k pull-up |
| 18 | RC3 / SCL | PCF8574 SCL | 4.7k pull-up |
| 23 | RC4 / SDA | PCF8574 SDA | 4.7k pull-up |
| 19 | RD0 | DHT22 DATA | 10k pull-up |
| 20 | RD1 | Durum LED'i (opsiyonel) | 220R seri |
| 39 / 40 | RB6 / RB7 | PICkit 3 PGC / PGD | Başka şeye bağlamayın |

PCF8574 modülü: P0=RS, P1=RW, P2=E, P3=Arka ışık, P4..P7=D4..D7.

## Nasıl çalışır

### Timer2: 1 ms zaman tabanı
`setup_timer_2(T2_DIV_BY_4, 249, 1)` ile 4 MHz / 4 = 1 MHz komut saati, 4'e bölünüp 250'de taşar: **tam 1 ms** kesme. Kesme her 1000 ms'de bir anemometre darbe sayısını okur.

### Timer1: anemometre darbe sayacı
Timer1 harici saat modunda (`T1_EXTERNAL_SYNC`) RC0/T1CKI pinindeki darbeleri **donanımla** sayar, işlemciyi meşgul etmez. Timer2 kesmesi her saniye Timer1 değerini okuyup sıfırlar. Son 3 saniyenin ortalaması alınır:

```
hız (m/s) = darbe/saniye × WIND_K     (varsayılan WIND_K = 0.667)
```

Kendi yaptığınız anemometre için `WIND_K ≈ 2·π·r·F / N` (r: kepçe merkezinin mile uzaklığı, N: turdaki darbe sayısı, F ≈ 2.5–3). Ayrıntılı kalibrasyon için `BAGLANTI_VE_NOTLAR.md` dosyasına bakın.

### Rüzgar yönü: ADC
AN0 ile +5V arasında 10k; her reed anahtar AN0'ı farklı bir direnç üzerinden GND'ye bağlar. Program okunan ADC değerine **en yakın** yönü seçer. 950 üstü "--" gösterir.

| Yön | Direnç | Beklenen ADC |
|---|---|---|
| K | 1k | 93 |
| KD | 2.2k | 184 |
| D | 3.9k | 287 |
| GD | 6.8k | 414 |
| G | 10k | 511 |
| GB | 15k | 614 |
| B | 27k | 746 |
| KB | 47k | 843 |

Basit sürümde reed anahtarlar yerine bir potansiyometre kullanılabilir (uçlar +5V ve GND, orta uç AN0).

### DHT22 hata kodları
Okuma başarısız olursa ekranda `DHT HATA:n` görünür:

| Kod | Anlamı |
|---|---|
| 1 | Sensör cevap vermedi (bağlantı / pull-up kontrol edin) |
| 2 | Hat LOW'da kaldı |
| 3 | Cevap sinyalinin HIGH kısmı bitmedi |
| 4 | Bit okuma sırasında zaman aşımı |
| 5 | Checksum hatası (veri bozuk) |

### Kalibrasyon modu
`#define CAL_MODE 1` yapılırsa ikinci satırda ham ADC değeri ve darbe sayısı gösterilir.

## Proteus simülasyonu

- **PIC16F887** özelliklerinde *Processor Clock Frequency* = **4MHz**, *Program File* = derlenen `.hex`.
- **LCD:** PCF8574 + LM016L. Bağlantı: P0=RS, P1=RW, P2=E, P4..P7=D4..D7. A0, A1, A2 → +5V (adres 0x27). SDA ve SCL'ye 4.7k pull-up.
- **DHT22:** Proteus kütüphanesindeki DHT22 modeli, DATA → RD0, 10k pull-up.
- **Anemometre:** RC0'a **DCLOCK** üreteci bağlayın (ör. 5 Hz → 5 × 0.667 ≈ 3.3 m/s).
- **Rüzgar gülü:** **POT-HG** potansiyometresi; uçlar +5V ve GND, orta uç AN0.

## PICkit 3 ile yükleme (MPLAB IPE)

1. CCS C'de *Compile* (F9) → `hava_istasyonu.hex` oluşur.
2. MPLAB IPE: Family = Mid-Range 8-bit, Device = **PIC16F887** → Apply.
3. Tool = PICkit3 → **Connect**.
4. Devreye harici 5V verin (LCD arka ışığı PICkit 3'ün verebileceğinden fazla akım çeker).
5. Source → Browse → `.hex` → **Program**.
6. PICkit 3 bağlantısı: 1=MCLR, 2=VDD, 3=GND, 4=PGD (RB7), 5=PGC (RB6), 6=boş.

## 3D modeller

- [Tam sürüm 3D model](https://claude.ai/artifact/YcJZtVH4erM6XToqWr1qTX)
- [Basit sürüm 3D model](https://claude.ai/artifact/Ach14Bc1W3idvmXReqLwvs)

> Not: Bu bağlantılar Claude üzerinde özel (private) paylaşımlardır; sahibinin hesabıyla açılır.

## Kaynak

- S. Bhosale, S. S. Dixit, "Agricon - Weather Monitoring System and Irrigation Controller", *IOSR Journal of Electronics and Communication Engineering (IOSR-JECE)*, 2012.
