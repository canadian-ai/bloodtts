// turkish_test.cpp - what our Turkish reader (bloodtts/backends/neutts/turkish/) turns written text into. No model needed.
// scripts/build-engine.sh builds and runs it.
#include <cstdio>
#include <memory>
#include <string>

#include "normaliser/base/Normaliser.h"
#include "normaliser/light/Registry.h"

extern "C" const char* neutts_data_dir(void) { return "."; }
extern "C" const char* neutts_japanese_dir(void) { return ""; }

int main() {
  const struct { const char* written; const char* said; } cases[] = {
      // Numbers, and the endings that lean on them.
      {"Toplam 1850 lira.", "Toplam bin sekiz yüz elli lira."},
      {"Nüfus 85.372.377 kişi.", "Nüfus seksen beş milyon üç yüz yetmiş iki bin üç yüz yetmiş yedi kişi."},
      {"1.000 kişi, 2.000 koltuk ve 1.001 gece.", "bin kişi, iki bin koltuk ve bin bir gece."},
      {"Ayşe Hanım, yarın saat 9'da burada olacak.", "Ayşe Hanım, yarın saat dokuzda burada olacak."},
      {"Cumhuriyet 1923’te kuruldu.", "Cumhuriyet bin dokuz yüz yirmi üçte kuruldu."},
      {"Saat 4'ü geçiyor, 14'e kadar bekle.", "Saat dördü geçiyor, on dörde kadar bekle."},
      {"Sıcaklık -5 derece.", "Sıcaklık eksi beş derece."},
      {"Boyu 1,75 metre, pi 3,05 değil.", "Boyu bir virgül yetmiş beş metre, pi üç virgül sıfır beş değil."},
      // Money.
      {"Toplam tutar 1.850,50 TL.", "Toplam tutar bin sekiz yüz elli lira elli kuruş."},
      {"Fiyatı 50 TL'ye düştü.", "Fiyatı elli liraya düştü."},
      {"₺100 veya $5, belki 12,5 €.", "yüz lira veya beş dolar, belki on iki avro elli sent."},
      {"Şirket 5 milyon TL yatırdı.", "Şirket beş milyon lira yatırdı."},
      {"Yalnızca 0,75 TL.", "Yalnızca yetmiş beş kuruş."},
      // Per cent, times, dates, ranges, fractions.
      {"Enflasyon %25'i aştı.", "Enflasyon yüzde yirmi beşi aştı."},
      {"%10-15 indirim, 20% kâr.", "yüzde on ila on beş indirim, yüzde yirmi kâr."},
      {"Toplantı 14:30'da, saat 09.05 değil.", "Toplantı on dört otuzda, saat dokuz sıfır beş değil."},
      {"12.01.2027 tarihinde görüşürüz.", "on iki ocak iki bin yirmi yedi tarihinde görüşürüz."},
      {"29 Ekim 1923", "yirmi dokuz Ekim bin dokuz yüz yirmi üç."},
      {"3-5 gün sürer, 2024-2025 sezonu.", "üç ila beş gün sürer, iki bin yirmi dört iki bin yirmi beş sezonu."},
      {"Maç 2-1 bitti.", "Maç iki bir bitti."},
      {"1/2 kilo, halkın 3/4'ü.", "yarım kilo, halkın dörtte üçü."},
      // Ordinals.
      {"3. kat, 19. yüzyıl ve 2. Dünya Savaşı.", "üçüncü kat, on dokuzuncu yüzyıl ve ikinci Dünya Savaşı."},
      {"1'inci oldu, 4'üncüyü geçti.", "birinci oldu, dördüncüyü geçti."},
      {"II. Dünya Savaşı, XIX. yüzyıl.", "ikinci Dünya Savaşı, on dokuzuncu yüzyıl."},
      {"Bölüm IV başlıyor.", "Bölüm dört başlıyor."},
      {"Oda 3. Sonra çık.", "Oda üç. Sonra çık."},
      // Units and phones.
      {"5 km yürüdük, hava 25°C.", "beş kilometre yürüdük, hava yirmi beş derece."},
      {"Hız 90 km/sa, ev 120 m².", "Hız saatte doksan kilometre, ev yüz yirmi metrekare."},
      {"0532 123 45 67", "sıfır beş yüz otuz iki, yüz yirmi üç, kırk beş, altmış yedi."},
      {"Kod 12345678.", "Kod bir iki üç dört beş altı yedi sekiz."},
      // Short forms, capitals and addresses. İ and I are two letters.
      {"Dr. Ali ile Prof. Dr. Işık geldi.", "Doktor Ali ile Profesör Doktor Işık geldi."},
      {"Elma, armut vb. meyveler.", "Elma, armut ve benzeri meyveler."},
      {"TBMM ve NATO toplandı.", "te be me me ve Nato toplandı."},
      {"KDV'yi ödedi.", "ke de ve'yi ödedi."},
      {"İSTANBUL IŞIL IŞIL", "İstanbul Işıl Işıl."},
      {"Bu ÇOK ÖNEMLİ bir konu.", "Bu Çok Önemli bir konu."},
      {"Bana bilgi@ornek.com.tr adresinden yaz.", "Bana bilgi et ornek nokta com nokta tr adresinden yaz."},
      {"5G ve A4 kâğıt.", "beş ge ve A dört kâğıt."},
      // Letters stay as they are, circumflex included.
      {"Hala, sen de geliyor musun? Hâlâ beni bekliyor musun?", "Hala, sen de geliyor musun? Hâlâ beni bekliyor musun?"},
      {"İğne oyası sabır istiyor, çığ düştü.", "İğne oyası sabır istiyor, çığ düştü."},
      {"Ahmet'in \"güzel\" evi & bahçesi", "Ahmet'in \"güzel\" evi ve bahçesi."},
  };
  const std::unique_ptr<normaliser::Normaliser> tr = normaliser::light::MakeNormaliser("tr");
  if (!tr) return std::puts("no Turkish reader in this build"), 1;
  int failed = 0;
  for (const auto& c : cases) {
    const std::string got = tr->Process(c.written, true);
    if (got != c.said) ++failed, std::printf("FAIL %s\n  wanted %s\n  got    %s\n", c.written, c.said, got.c_str());
  }
  std::printf("%zu Turkish lines, %d failed\n", sizeof cases / sizeof *cases, failed);
  return failed != 0;
}
