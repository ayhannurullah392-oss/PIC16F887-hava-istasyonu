// =====================================================================
//  PIC16F887 ILE DIJITAL HAVA ISTASYONU
//  Derleyici : CCS C (PIC C Compiler)      Programlayici: PICkit 3
//  Kristal   : 4 MHz (XT)
//
//  Olculenler: Sicaklik + Nem (DHT22), Ruzgar hizi (anemometre puls),
//              Ruzgar yonu (8 reed + direnc merdiveni, ADC)
//
//  PIN BAGLANTILARI
//   RC4 (23) SDA  -> PCF8574 SDA   (4.7k pull-up 5V)
//   RC3 (18) SCL  -> PCF8574 SCL   (4.7k pull-up 5V)
//   RD0 (19)      -> DHT22 DATA    (10k pull-up 5V)
//   RC0 (15) T1CKI-> Anemometre cikisi (10k pull-up; reed ise +100nF GND)
//   RA0 (2)  AN0  -> Ruzgar gulu direnc merdiveni (10k pull-up 5V)
//   RD1 (20)      -> Durum LED'i (opsiyonel, 220R)
//   RB6/RB7/MCLR  -> PICkit 3 icin BOS birakin
//
//  Zamanlama:
//   Timer2 -> 1 ms kesme (tam), her 1 s'de Timer1 puls sayisi okunur
//   Timer1 -> RC0'dan gelen anemometre pulslarini donanimsal sayar
//   DHT22  -> ornekleme yontemi (zamanlayici kullanmaz)
// =====================================================================
#include <16F887.h>
#device ADC=10
#fuses XT, NOWDT, PUT, MCLR, NOPROTECT, NOCPD, NOBROWNOUT, NOIESO, NOFCMEN, NOLVP, NODEBUG
#use delay(clock=4000000)
#use i2c(MASTER, SDA=PIN_C4, SCL=PIN_C3, FORCE_HW, SLOW)

// -------------------------- AYARLAR ----------------------------------
#define CAL_MODE     0        // 1 yaparsaniz 2. satirda ham ADC ve puls gorunur
#define DHT_PIN      PIN_D0
#define LED_PIN      PIN_D1

// Ruzgar hizi katsayisi: 1 puls/saniye kac m/s?  (kalibrasyon notuna bakin)
// Yaygin kepceli anemometre: 1 Hz = 2.4 km/h = 0.667 m/s
#define WIND_K       0.667

// Ruzgar gulu: her yon icin beklenen ADC degeri (10 bit, 0..1023)
// 10k pull-up + reed ile GND'ye: N=1k NE=2.2k E=3.9k SE=6.8k
//                                 S=10k SW=15k W=27k NW=47k
const int16 vane_adc[8] = { 93, 184, 287, 414, 511, 614, 746, 843 };
const char  yon_h1[8] = { 'K','K','D','G','G','G','B','K' };   // K KD D GD G GB B KB
const char  yon_h2[8] = { ' ','D',' ','D',' ','B',' ','B' };
#define VANE_OPEN    950      // bunun ustu = hicbir reed kapali degil

// ------------------------- LCD (PCF8574) SURUCUSU --------------------
#define EKR_RS    0x01
#define EKR_EN    0x04
#define ISIK_BITI    0x08

int8 ekr_adres = 0x4E;        // 0x27 << 1  (PCF8574A ise 0x7E)
int8 ekr_isik   = ISIK_BITI;
int8 ekr_sutun  = 0;

void ekr_yaz4(int8 d)
{
   d |= ekr_isik;
   i2c_start();
   i2c_write(ekr_adres);
   i2c_write(d | EKR_EN);
   i2c_write(d & 0xFB);
   i2c_stop();
   delay_us(50);
}

void ekr_gonder(int8 val, int8 rs)
{
   ekr_yaz4((val & 0xF0) | rs);
   ekr_yaz4(((val << 4) & 0xF0) | rs);
}

void ekr_komut(int8 c)
{
   ekr_gonder(c, 0);
   if (c < 4) delay_ms(2);
}

void ekr_baslat(void)
{
   delay_ms(50);
   i2c_start(); i2c_write(ekr_adres); i2c_write(ekr_isik); i2c_stop();
   ekr_yaz4(0x30); delay_ms(5);
   ekr_yaz4(0x30); delay_us(150);
   ekr_yaz4(0x30); delay_us(150);
   ekr_yaz4(0x20); delay_us(150);
   ekr_komut(0x28);
   ekr_komut(0x0C);
   ekr_komut(0x06);
   ekr_komut(0x01);
   ekr_sutun = 0;
}

void ekr_git(int8 x, int8 y)
{
   int8 a;
   a = (y == 2) ? 0x40 : 0x00;
   a += (x - 1);
   ekr_komut(0x80 | a);
   ekr_sutun = x - 1;
}

void ekr_putc(char c)
{
   switch (c)
   {
      case '\f': ekr_komut(0x01); ekr_sutun = 0; break;
      case '\n': ekr_git(1, 2);           break;
      default:   ekr_gonder(c, EKR_RS); ekr_sutun++;
   }
}

void ekr_satir_doldur(void)
{
   while (ekr_sutun < 16) ekr_putc(' ');
}

void ekr_ondalik(signed int16 v)     // 235 -> "23.5", -53 -> "-5.3"
{
   int16 a;
   if (v < 0) { ekr_putc('-'); a = (int16)(-v); }
   else       { a = (int16)v; }
   printf(ekr_putc, "%lu.%u", a / 10, (int8)(a % 10));
}

// ------------------------------ DHT22 --------------------------------
// RD0 dogrudan register uzerinden kullanilir (hizli ve kesin zamanlama).
// Her bitin yukselen kenarindan ~35-40us sonra hat okunur:
// '0' biti ~27us HIGH (o anda hat LOW), '1' biti ~70us HIGH (hat HIGH).
#use fast_io(D)
#byte DPORT = 0x08            // PORTD
#byte DTRIS = 0x88            // TRISD
#bit  DHT_VERI = DPORT.0      // RD0 seviyesi
#bit  DHT_YON  = DTRIS.0      // 1 = giris (hat serbest), 0 = cikis

int16        dht_hum;    // % x10  (652 = %65.2)
signed int16 dht_temp;   // C x10  (235 = 23.5 C)
int8         dht_hata;   // 0=yok 1=cevap yok 2=hat LOW'da kaldi 3=cevap HIGH bitmedi
                         // 4=bit okuma zaman asimi 5=checksum hatasi

// Hat 'seviye' durumunda kaldigi surece bekle. Zaman asiminda 0 doner.
int1 dht_bekle(int1 seviye)
{
   int8 n = 0;
   while (DHT_VERI == seviye)
   {
      if (++n > 250) return 0;   // 4 MHz'de ~1.5 ms ust sinir
   }
   return 1;
}

int1 dht22_read(void)
{
   int8 b[5];
   int8 i, j, x;

   dht_hata = 0;
   DHT_VERI = 0;                 // cikis mandalini LOW yap
   DHT_YON  = 0;                 // hatti LOW'a cek (baslatma sinyali)
   delay_ms(18);
   disable_interrupts(GLOBAL);
   DHT_YON  = 1;                 // hatti birak, 10k pull-up yukari ceker

   // Sensor cevabi: once HIGH (20-40us), sonra 80us LOW, sonra 80us HIGH
   if      (!dht_bekle(1)) dht_hata = 1;
   else if (!dht_bekle(0)) dht_hata = 2;
   else if (!dht_bekle(1)) dht_hata = 3;

   for (i = 0; dht_hata == 0 && i < 5; i++)
   {
      x = 0;
      for (j = 0; j < 8; j++)
      {
         if (!dht_bekle(0)) { dht_hata = 4; break; }   // 50us LOW bitsin
         delay_us(30);
         x <<= 1;
         if (DHT_VERI)
         {
            x |= 1;                                    // hala HIGH -> '1'
            if (!dht_bekle(1)) { dht_hata = 4; break; }
         }
      }
      b[i] = x;
   }
   enable_interrupts(GLOBAL);

   if (dht_hata) return 0;
   if ((int8)(b[0] + b[1] + b[2] + b[3]) != b[4]) { dht_hata = 5; return 0; }

   dht_hum  = make16(b[0], b[1]);
   dht_temp = (signed int16)make16(b[2] & 0x7F, b[3]);
   if (b[2] & 0x80) dht_temp = -dht_temp;
   return 1;
}

// ----------------------- 1 ms ZAMAN TABANI ---------------------------
int16 ms_count    = 0;
int16 wind_pulses = 0;     // son 1 saniyedeki puls sayisi
int1  sec_flag    = 0;

#INT_TIMER2
void timer2_isr(void)
{
   if (++ms_count >= 1000)
   {
      ms_count    = 0;
      wind_pulses = get_timer1();
      set_timer1(0);
      sec_flag    = 1;
   }
}

// ----------------------------- RUZGAR YONU ---------------------------
int16 vane_raw;

int8 read_vane(void)          // 0..7 yon indeksi, 0xFF = gecersiz
{
   int8 i, best;
   int16 d, best_d;

   set_adc_channel(0);
   delay_us(20);
   vane_raw = read_adc();
   if (vane_raw > VANE_OPEN) return 0xFF;

   best = 0;
   best_d = 0xFFFF;
   for (i = 0; i < 8; i++)                 // en yakin kalibrasyon degeri
   {
      if (vane_raw > vane_adc[i]) d = vane_raw - vane_adc[i];
      else                        d = vane_adc[i] - vane_raw;
      if (d < best_d) { best_d = d; best = i; }
   }
   return best;
}

// ================================ MAIN ===============================
void main(void)
{
   int16 p[3] = { 0, 0, 0 };   // son 3 saniyenin pulslari (ortalama icin)
   int8  idx = 0;
   int8  sec = 0;
   int8  yon;
   int1  dht_ok = 0;
   int16 psum, ws10;
   float ws;

   setup_adc_ports(sAN0);
   setup_adc(ADC_CLOCK_DIV_8);             // 4 MHz / 8 -> Tad = 2 us
   set_adc_channel(0);

   setup_timer_1(T1_EXTERNAL_SYNC | T1_DIV_BY_1);       // RC0 puls sayaci
   set_timer1(0);
   setup_timer_2(T2_DIV_BY_4, 249, 1);                  // 1MHz/4/250 = tam 1 ms

   set_tris_d(0xFD);           // RD0 giris (DHT22), RD1 cikis (LED), digerleri giris
   output_low(LED_PIN);

   ekr_baslat();
   printf(ekr_putc, "\fHAVA ISTASYONU");
   ekr_git(1, 2);
   printf(ekr_putc, "PIC16F887");
   delay_ms(2000);             // DHT22 acilis suresi (>1 s)
   ekr_putc('\f');

   enable_interrupts(INT_TIMER2);
   enable_interrupts(GLOBAL);

   while (TRUE)
   {
      if (!sec_flag) continue;
      sec_flag = 0;
      output_toggle(LED_PIN);

      // ---- Ruzgar hizi: 3 saniyelik kayan ortalama ----
      p[idx] = wind_pulses;
      if (++idx >= 3) idx = 0;
      psum = p[0] + p[1] + p[2];
      ws   = ((float)psum / 3.0) * WIND_K;      // m/s
      ws10 = (int16)(ws * 10.0 + 0.5);         // x10

      // ---- Ruzgar yonu ----
      yon = read_vane();

      // ---- DHT22: en fazla 2 saniyede bir okunabilir ----
      if (++sec >= 2)
      {
         sec = 0;
         dht_ok = dht22_read();
      }

      // ---- 1. satir:  T:23.5'C H:65.2% ----
      ekr_git(1, 1);
      if (dht_ok)
      {
         printf(ekr_putc, "T:");
         ekr_ondalik(dht_temp);
         ekr_putc(0xDF);                      // derece isareti
         printf(ekr_putc, "C H:");
         ekr_ondalik((signed int16)dht_hum);
         ekr_putc('%');
      }
      else
      {
         printf(ekr_putc, "DHT HATA:%u", dht_hata);
      }
      ekr_satir_doldur();

      // ---- 2. satir:  R:12.3m/s Yon:KD ----
      ekr_git(1, 2);
#if CAL_MODE
      printf(ekr_putc, "ADC:%4lu P:%lu", vane_raw, wind_pulses);
#else
      printf(ekr_putc, "R:");
      ekr_ondalik((signed int16)ws10);
      printf(ekr_putc, "m/s Yon:");
      if (yon == 0xFF)
         printf(ekr_putc, "--");
      else
      {
         ekr_putc(yon_h1[yon]);
         ekr_putc(yon_h2[yon]);
      }
#endif
      ekr_satir_doldur();
   }
}
