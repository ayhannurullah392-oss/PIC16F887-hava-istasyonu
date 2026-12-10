// =====================================================================
//  LCD TEST  -  PIC16F887 + LCD1602 + PCF8574 I2C modul (HW-61)
//  Derleyici : CCS C (PIC C Compiler)
//  Kristal   : 4 MHz (pin 13/14, 2x22pF)
//  I2C       : Donanim I2C  SDA=RC4 (pin 23), SCL=RC3 (pin 18)
//  Modul pinleri: P0=RS P1=RW P2=E P3=Isik P4..P7=D4..D7
//
//  Calisma: Once 0x27 (yazma 0x4E), olmazsa 0x3F (yazma 0x7E) adresini
//  dener. Hicbiri cevap vermezse RD1'e bagli LED hizli yanip soner.
//  Basarili ise 1. satirda "LCD TEST OK", 2. satirda sayac gorursunuz.
// =====================================================================
#include <16F887.h>
#fuses XT, NOWDT, PUT, MCLR, NOPROTECT, NOCPD, NOBROWNOUT, NOIESO, NOFCMEN, NOLVP, NODEBUG
#use delay(clock=4000000)
#use i2c(MASTER, SDA=PIN_C4, SCL=PIN_C3, FORCE_HW, SLOW)

#define LED_PIN   PIN_D1      // opsiyonel durum LED'i (220R ile)

// ------------------------- LCD (PCF8574) SURUCUSU --------------------
#define EKR_RS    0x01
#define EKR_RW    0x02
#define EKR_EN    0x04
#define ISIK_BITI    0x08

int8 ekr_adres = 0x4E;        // 8-bit yazma adresi (0x27 << 1)
int8 ekr_isik   = ISIK_BITI;      // arka isik acik
int8 ekr_sutun  = 0;

int1 ekr_var_mi(int8 addr8)   // cihaz ACK verirse 1 doner
{
   int1 ack;
   i2c_start();
   ack = i2c_write(addr8);   // 0 = ACK
   i2c_stop();
   return (ack == 0);
}

// d: ust 4 bit = veri (D7..D4), alt bitler = RS
void ekr_yaz4(int8 d)
{
   d |= ekr_isik;
   i2c_start();
   i2c_write(ekr_adres);
   i2c_write(d | EKR_EN);    // E = 1
   i2c_write(d & 0xFB);      // E = 0  (dusen kenarda LCD okur)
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
   if (c < 4) delay_ms(2);   // clear / home uzun surer
}

void ekr_baslat(void)
{
   delay_ms(50);
   i2c_start(); i2c_write(ekr_adres); i2c_write(ekr_isik); i2c_stop();
   ekr_yaz4(0x30); delay_ms(5);
   ekr_yaz4(0x30); delay_us(150);
   ekr_yaz4(0x30); delay_us(150);
   ekr_yaz4(0x20); delay_us(150);   // 4-bit moda gec
   ekr_komut(0x28);    // 4-bit, 2 satir, 5x8
   ekr_komut(0x0C);    // ekran acik, imlec kapali
   ekr_komut(0x06);    // otomatik saga kay
   ekr_komut(0x01);    // temizle
   ekr_sutun = 0;
}

void ekr_git(int8 x, int8 y)       // x: 1..16, y: 1..2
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

void ekr_satir_doldur(void)              // satirin kalanini bosluk ile doldur
{
   while (ekr_sutun < 16) ekr_putc(' ');
}
// ---------------------------------------------------------------------

void main(void)
{
   int16 n = 0;

   output_low(LED_PIN);
   delay_ms(100);

   if (ekr_var_mi(0x4E))      ekr_adres = 0x4E;   // PCF8574  (0x27)
   else if (ekr_var_mi(0x7E)) ekr_adres = 0x7E;   // PCF8574A (0x3F)
   else
   {
      while (TRUE)                              // modul bulunamadi
      {
         output_toggle(LED_PIN);
         delay_ms(100);
      }
   }

   ekr_baslat();
   printf(ekr_putc, "\fLCD TEST OK");
   ekr_git(1, 2);
   printf(ekr_putc, "Adres: 0x%02X", ekr_adres >> 1);
   delay_ms(2000);

   while (TRUE)
   {
      ekr_git(1, 2);
      printf(ekr_putc, "Sayac: %lu", n++);
      ekr_satir_doldur();
      output_toggle(LED_PIN);
      delay_ms(500);
   }
}
