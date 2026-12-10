# PIC16F887 Dijital Hava İstasyonu: Bağlantılar ve Notlar

## Saat: 4 MHz
Kod 4 MHz kristal için ayarlandı: `#fuses XT`, `#use delay(clock=4000000)`, Timer2 = 1 ms zaman tabanı (1MHz/4/250), Timer0 = 1 µs/tik (DHT22 bit ölçümü), ADC saati Fosc/8.

## Dosyalar
- `lcd_test.c`: Önce bunu yükleyin. LCD ve I2C modülünün çalıştığını gösterir.
- `hava_istasyonu.c`: Tam program (sıcaklık, nem, rüzgar hızı, rüzgar yönü).

İki dosya da tek başına derlenir (CCS C, ek kütüphane gerekmez).

## Pin bağlantı tablosu

| PIC pini | İsim | Bağlantı | Not |
|---|---|---|---|
| 1 | MCLR | 10k ile +5V, PICkit 3 pin 1 | |
| 11, 32 | VDD | +5V | 100nF kondansatör ile GND'ye |
| 12, 31 | VSS | GND | |
| 13 / 14 | OSC1 / OSC2 | 4 MHz kristal (XT sigortası) | her uçtan 22pF GND'ye |
| 2 | RA0 / AN0 | Rüzgar gülü direnç merdiveni | 10k ile +5V'a pull-up |
| 15 | RC0 / T1CKI | Anemometre çıkışı | 10k pull-up (reed ise +100nF GND'ye) |
| 18 | RC3 / SCL | PCF8574 SCL | 4.7k pull-up |
| 23 | RC4 / SDA | PCF8574 SDA | 4.7k pull-up |
| 19 | RD0 | DHT22 DATA | 10k pull-up |
| 20 | RD1 | Durum LED'i (opsiyonel) | 220R seri |
| 39 / 40 | RB6 / RB7 | PICkit 3 PGC / PGD | Başka şeye bağlamayın |

PCF8574 modülü (HW-61): P0=RS, P1=RW, P2=E, P3=Arka ışık, P4..P7=D4..D7, adres 0x27 (A0-A2 = 1).
Modül 0x3F ise (PCF8574A) test programı bunu kendisi bulur. Ana programda `lcd_addr = 0x7E` yapın.

## LCD ekran düzeni
```
T:23.5°C H:65.2%
R:3.4m/s Yon:KD
```
Yönler: K, KD, D, GD, G, GB, B, KB (Kuzey, Kuzeydoğu, Doğu, ...).

## Rüzgar hızı kalibrasyonu
Program her saniye RC0'daki darbe sayısını (Timer1) okur ve son 3 saniyenin ortalamasını alır:

`hız (m/s) = darbe/saniye × WIND_K`

- Hazır kepçeli anemometrelerde genelde 1 darbe/s = 2.4 km/h = **0.667 m/s** (varsayılan).
- Kendi yaptığınız anemometre için: `WIND_K ≈ 2·π·r·F / N`
  - r = kepçe merkezinin mile uzaklığı (metre), N = bir turdaki darbe sayısı (mıknatıs sayısı),
  - F = kepçe faktörü (yaklaşık 2.5–3; tam değer için deney gerekir).
- Pratik kalibrasyon: Rüzgarsız bir günde arabada camdan tutun (ör. 20 km/h = 5.56 m/s), `CAL_MODE 1` yapıp ekrandaki `P:` (darbe/s) değerini okuyun. `WIND_K = 5.56 / P`.

## Rüzgar gülü (ADC) kalibrasyonu
Önerilen devre: AN0 ile +5V arasında 10k, her reed anahtarı AN0'ı bir direnç üzerinden GND'ye bağlar.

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

Program okunan değere **en yakın** tablodaki değeri seçer, sınır değeri girmeniz gerekmez. 950 üstü "--" gösterir (hiçbir reed kapalı değil).
Gerçek devrede: `#define CAL_MODE 1` yapın, gülü sırayla 8 yöne çevirip ekranda yazan `ADC:` değerlerini not alın, `vane_adc[8]` dizisine yazın, `CAL_MODE 0` yapıp tekrar derleyin.

## Proteus simülasyonu
- LCD: PCF8574 + LM016L, yukarıdaki pin eşlemesiyle; A0-A2 = 1, SDA/SCL'ye pull-up.
- DHT22: Proteus kütüphanesindeki DHT22 modeli, DATA'ya 10k pull-up.
- Anemometre: RC0'a DCLOCK (ör. 5 Hz) bağlayın → 5 × 0.667 = 3.3 m/s görmelisiniz.
- Rüzgar gülü: Şemadaki gibi RV2 potansiyometresi (uçlar +5V ve GND, orta uç AN0). Çevirdikçe ADC 0..1023 arası değişir ve en yakın yön gösterilir (ör. 0..138 arası K, 950 üstü "--").
- PIC özelliklerinde Processor Clock Frequency = **4MHz** ve Program File = `.hex` olmalı.

## PICkit 3 ile yükleme (MPLAB IPE)
1. CCS C'de `Compile` (F9) → proje klasöründe `hava_istasyonu.hex` oluşur.
2. MPLAB IPE'yi açın: Family = Mid-Range 8-bit, Device = **PIC16F887** → Apply.
3. Tool = PICkit3 seçip **Connect**.
4. Devreye harici 5V verin (LCD arka ışığı PICkit 3'ün verebileceğinden fazla akım çeker). Sadece PIC'i beslemek isterseniz: Settings → Advanced Mode → Power → "Power target circuit from Tool" (5V).
5. Source → Browse → `.hex` dosyasını seçin → **Program**. "Programming complete" mesajını görün.
6. PICkit 3 bağlantısı: 1=MCLR (pin 1), 2=VDD, 3=GND, 4=PGD (RB7, pin 40), 5=PGC (RB6, pin 39), 6=boş.

Not: Kodda `NOLVP` sigortası var, bu sayede RB3 normal pin olarak kalır ve PICkit 3 yüksek voltaj (normal) programlama yapar.
