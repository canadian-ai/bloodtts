// Modified by Canadian AI Solutions Inc. for BloodTTS, 2026: this file is an addition to Neuphonic's NeuTTS runtime.
// The runtime reads nine languages and Turkish isn't one of them. It follows src/italian/normalise.cpp.
#include "normaliser/turkish/normalise.h"

#include <array>
#include <map>
#include <set>
#include <vector>

#include <unicode/locid.h>
#include <unicode/uchar.h>

#include "normaliser/base/PyUnicode.h"

namespace normaliser::turkish {

namespace {

using U = icu::UnicodeString;

U Group(icu::RegexMatcher& m, int32_t g) {
  UErrorCode status = U_ZERO_ERROR;
  return m.group(g, status);
}

bool Matched(icu::RegexMatcher& m, int32_t g) {
  UErrorCode status = U_ZERO_ERROR;
  return m.start(g, status) >= 0;
}

IcuRegex Re(const U& pattern) { return py::CompileRegex(pattern); }
IcuRegex ReI(const U& pattern) { return py::CompileRegex(pattern, py::kIgnoreCase); }

// Turkish has two letters i: I/ı and İ/i. Everything that changes case has to know.
U Lower(U s) { return s.toLower(icu::Locale("tr")); }

/// First letter as written, the rest small: a word shouted in capitals.
U Calm(const U& word) {
  const int32_t n = U16_LENGTH(word.char32At(0));
  return U(word, 0, n) + Lower(U(word, n));
}

bool IsVowel(UChar32 c) { return U(u"aeıioöuüâîûAEIİOÖUÜÂÎÛ").indexOf(c) >= 0; }

U Trim(U s) { return s.trim(); }

/// Both endings a number's last word takes: "third" and "in three" (as in a fraction, üçte bir).
struct Ending { const char16_t* word; const char16_t* ordinal; const char16_t* in; };
const Ending kEndings[] = {
    {u"sıfır", u"sıfırıncı", u"sıfırda"},   {u"bir", u"birinci", u"birde"},          {u"iki", u"ikinci", u"ikide"},
    {u"üç", u"üçüncü", u"üçte"},            {u"dört", u"dördüncü", u"dörtte"},       {u"beş", u"beşinci", u"beşte"},
    {u"altı", u"altıncı", u"altıda"},       {u"yedi", u"yedinci", u"yedide"},        {u"sekiz", u"sekizinci", u"sekizde"},
    {u"dokuz", u"dokuzuncu", u"dokuzda"},   {u"on", u"onuncu", u"onda"},             {u"yirmi", u"yirminci", u"yirmide"},
    {u"otuz", u"otuzuncu", u"otuzda"},      {u"kırk", u"kırkıncı", u"kırkta"},       {u"elli", u"ellinci", u"ellide"},
    {u"altmış", u"altmışıncı", u"altmışta"}, {u"yetmiş", u"yetmişinci", u"yetmişte"}, {u"seksen", u"sekseninci", u"seksende"},
    {u"doksan", u"doksanıncı", u"doksanda"}, {u"yüz", u"yüzüncü", u"yüzde"},          {u"bin", u"bininci", u"binde"},
    {u"milyon", u"milyonuncu", u"milyonda"}, {u"milyar", u"milyarıncı", u"milyarda"}, {u"trilyon", u"trilyonuncu", u"trilyonda"},
};

U WithEnding(const U& words, const char16_t* Ending::*which) {
  const int32_t at = words.lastIndexOf(u' ') + 1;
  const U last(words, at);
  for (const Ending& e : kEndings) {
    if (last == U(e.word)) return U(words, 0, at) + U(e.*which);
  }
  return words;
}

/// A number and the ending after its apostrophe are one word when said: 9'da -> dokuzda, 4'ü -> dördü.
U Joined(U words, const U& ending) {
  if (ending.isEmpty()) return words;
  if (words.endsWith(U(u"dört")) && IsVowel(ending.char32At(0))) words.setCharAt(words.length() - 1, u'd');
  return words + ending;
}

/// TL is said "lira", so an ending written for "te le" changes its vowels: TL'ye -> liraya, TL'den -> liradan.
U AfterLira(U ending) {
  ending.findAndReplace(u"e", u"a");
  ending.findAndReplace(u"i", u"ı");
  return ending;
}

const char16_t* const kMonths[] = {u"ocak",   u"şubat",   u"mart",  u"nisan", u"mayıs", u"haziran",
                                   u"temmuz", u"ağustos", u"eylül", u"ekim",  u"kasım", u"aralık"};

int RomanValue(const U& s) {
  const auto value = [](UChar c) { return c == u'I' ? 1 : c == u'V' ? 5 : c == u'X' ? 10 : c == u'L' ? 50 : c == u'C' ? 100 : c == u'D' ? 500 : 1000; };
  int sum = 0;
  for (int32_t i = 0; i < s.length(); ++i) {
    const int v = value(s.charAt(i));
    sum += i + 1 < s.length() && value(s.charAt(i + 1)) > v ? -v : v;
  }
  return sum;
}

/// Acronyms people say as a word. The rest are spelled: TBMM -> te be me me.
const std::set<U>& SaidAsWords() {
  static const std::set<U> words = {
      u"NATO", u"UNESCO", u"UNICEF", u"FIFA", u"UEFA", u"NASA", u"AIDS", u"COVID", u"OPEC", u"TÜBİTAK", u"ASELSAN", u"ROKETSAN",
      u"HAVELSAN", u"BOTAŞ", u"TÜİK", u"TOKİ", u"KOBİ", u"YÖK", u"MİT", u"İHA", u"SİHA", u"TEDAŞ", u"İSKİ", u"AFAD", u"PIN", u"SIM",
      u"TÜSİAD", u"MÜSİAD", u"KOSGEB", u"BAĞKUR", u"TOGG", u"İETT", u"WIFI", u"TOEFL", u"IELTS"};
  return words;
}

}  // namespace

TurkishNormaliser::TurkishNormaliser() {
  num_lang_ = "tr";
  decimal_sep_ = u",";
  thousands_sep_ = u".";
  decimal_word_ = u"virgül";
  range_word_ = u"ila";
  minus_word_ = u"eksi";
  percent_word_ = u"yüzde";
  ampersand_word_ = u"ve";
  degree_word_ = u"derece";
  cap_initial_number_ = false;   // it would write "Iki", which is another vowel here

  letter_names_ = {
      {u"A", u"a"},   {u"B", u"be"}, {u"C", u"ce"}, {u"Ç", u"çe"}, {u"D", u"de"},   {u"E", u"e"},   {u"F", u"fe"},     {u"G", u"ge"},
      {u"Ğ", u"yumuşak ge"}, {u"H", u"he"}, {u"I", u"ı"}, {u"İ", u"i"}, {u"J", u"je"}, {u"K", u"ke"}, {u"L", u"le"},   {u"M", u"me"},
      {u"N", u"ne"},  {u"O", u"o"},  {u"Ö", u"ö"},  {u"P", u"pe"}, {u"Q", u"kü"},   {u"R", u"re"},  {u"S", u"se"},     {u"Ş", u"şe"},
      {u"T", u"te"},  {u"U", u"u"},  {u"Ü", u"ü"},  {u"V", u"ve"}, {u"W", u"dablyu"}, {u"X", u"iks"}, {u"Y", u"ye"},   {u"Z", u"ze"},
  };
  acronym_method_ = AcronymMethod::kNames;

  keep_marks_ = {u';', u':', u'"'};
  keep_hyphen_ = true;
  allowed_pattern_ = u"[^À-ɏa-zA-Z0-9\\s.,!?;:'\\\"-]+";
  punct_cleaner_pattern_ = u"([\\.,!\\?—]*)(([^!\\.,\\?—]+[.,]{0,1})+)([\\.,!\\?\"—]*)";
  FinalizeSetup();
}

U TurkishNormaliser::Cardinal(const std::string& written) const {
  static const char16_t* const ones[] = {u"", u"bir", u"iki", u"üç", u"dört", u"beş", u"altı", u"yedi", u"sekiz", u"dokuz"};
  static const char16_t* const tens[] = {u"", u"on", u"yirmi", u"otuz", u"kırk", u"elli", u"altmış", u"yetmiş", u"seksen", u"doksan"};
  static const char16_t* const scales[] = {u"", u"bin", u"milyon", u"milyar", u"trilyon"};
  const size_t start = written.find_first_not_of('0');
  if (start == std::string::npos) return u"sıfır";
  const std::string n = written.substr(start);
  if (n.size() > 15) return Digits(FromUtf8(written));
  U out;
  const auto add = [&out](const char16_t* w) {
    if (!*w) return;
    if (!out.isEmpty()) out += u' ';
    out += U(w);
  };
  const size_t groups = (n.size() + 2) / 3;
  const std::string padded = std::string(groups * 3 - n.size(), '0') + n;
  for (size_t g = 0; g < groups; ++g) {
    const int h = padded[g * 3] - '0', t = padded[g * 3 + 1] - '0', o = padded[g * 3 + 2] - '0';
    const size_t scale = groups - 1 - g;
    if (h + t + o == 0) continue;
    if (h > 1) add(ones[h]);
    if (h) add(u"yüz");
    add(tens[t]);
    if (!(scale == 1 && h == 0 && t == 0 && o == 1)) add(ones[o]);   // 1000 is "bin", not "bir bin"
    add(scales[scale]);
  }
  return out;
}

U TurkishNormaliser::Ordinal(const std::string& n) const { return WithEnding(Cardinal(n), &Ending::ordinal); }

U TurkishNormaliser::DigitWord(const U& d) const {
  try {
    return Cardinal(py::IntDigits(d));
  } catch (const std::exception&) {
    return d;
  }
}

U TurkishNormaliser::Speller(const U& input) const {
  if (SaidAsWords().count(input)) return Calm(input);
  return SpellNames(input);
}

/// "1.850,5", "0532" or "3,05" in words. A zero that is written is said.
U TurkishNormaliser::Number(const U& written) const {
  const auto read = [this](const U& digits) {
    U out;
    int32_t i = 0;
    for (; i + 1 < digits.length() && digits.charAt(i) == u'0'; ++i) out += u"sıfır ";
    return out + Cardinal(py::IntDigits(U(digits, i)));
  };
  U whole = written, part;
  const int32_t comma = written.indexOf(u',');
  if (comma >= 0) {
    whole = U(written, 0, comma);
    part = U(written, comma + 1);
  }
  whole.findAndReplace(u".", u"");
  U out = read(whole);
  if (!part.isEmpty()) out += u" virgül " + (part.length() > 3 ? Digits(part) : read(part));
  return out;
}

U TurkishNormaliser::ExpandNumbers(const U& text_in) const {
  U text = text_in;
  const U kNum = u"(?:\\d{1,3}(?:\\.\\d{3})+|\\d+)(?:,\\d+)?";
  const U kStart = u"(?<![\\d.,])";
  const U kLetters = u"a-zçğıöşüâîû";

  // Phone numbers, in the groups people say them in.
  static const IcuRegex phone = Re(
      u"(?<![\\d.,])(\\+\\s?90[\\s-]?|0)\\s?\\(?([2-5]\\d{2})\\)?[\\s-]?(\\d{3})[\\s-]?(\\d{2})[\\s-]?(\\d{2})(?!\\d)");
  text = phone.ReplaceAllFn(text, [&](icu::RegexMatcher& m) {
    U out = Group(m, 1).startsWith(u"0") ? U(u"sıfır") : U(u"artı doksan");
    out += u" " + Number(Group(m, 2));
    for (int32_t g = 3; g <= 5; ++g) out += u", " + Number(Group(m, g));
    return out;
  });

  static const IcuRegex iso = Re(u"(?<![\\d.,/-])((?:19|20)\\d\\d)-(0[1-9]|1[0-2])-(0[1-9]|[12]\\d|3[01])(?![\\d-])");
  text = iso.ReplaceAll(text, u"$3.$2.$1");
  static const IcuRegex date = Re(
      u"(?<![\\d.,/-])(0?[1-9]|[12]\\d|3[01])([/.-])(0?[1-9]|1[0-2])\\2(\\d{4})(?:'([" + kLetters + u"]+))?(?!\\d|[/.,-]\\d)");
  text = date.ReplaceAllFn(text, [&](icu::RegexMatcher& m) {
    const U month = kMonths[std::stoi(py::IntDigits(Group(m, 3))) - 1];
    return Cardinal(py::IntDigits(Group(m, 1))) + u" " + month + u" " +
           Joined(Cardinal(py::IntDigits(Group(m, 4))), Matched(m, 5) ? Group(m, 5) : U());
  });

  // Times: 14:30, and 14.30 after "saat".
  const auto clock = [&](icu::RegexMatcher& m, int32_t g) {
    U out = Cardinal(py::IntDigits(Group(m, g)));
    const U minutes = Group(m, g + 1);
    if (minutes != u"00") out += u" " + Number(minutes);
    return Joined(out, Matched(m, g + 2) ? Group(m, g + 2) : U());
  };
  static const IcuRegex colon = Re(u"(?<![\\d:.,])([01]?\\d|2[0-4]):([0-5]\\d)(?:'([" + kLetters + u"]+))?(?!\\d|:\\d)");
  text = colon.ReplaceAllFn(text, [&](icu::RegexMatcher& m) { return clock(m, 1); });
  static const IcuRegex dot = Re(u"(?<!\\w)([Ss]aat(?:ler)?\\s+)([01]?\\d|2[0-4])\\.([0-5]\\d)(?:'([" + kLetters + u"]+))?(?!\\d|[.,]\\d)");
  text = dot.ReplaceAllFn(text, [&](icu::RegexMatcher& m) { return Group(m, 1) + clock(m, 2); });

  // "Per cent" comes before the number, wherever the sign was written.
  static const IcuRegex percent = Re(
      u"(?:%\\s?(" + kNum + u")(?:\\s?[-–]\\s?%?(" + kNum + u"))?|" + kStart + u"(" + kNum + u")\\s?%)(?:'([" + kLetters + u"]+))?");
  text = percent.ReplaceAllFn(text, [&](icu::RegexMatcher& m) {
    U out = u"yüzde " + Number(Group(m, Matched(m, 1) ? 1 : 3));
    if (Matched(m, 2)) out += u" ila " + Number(Group(m, 2));
    return Joined(out, Matched(m, 4) ? Group(m, 4) : U());
  });

  struct Coin { const char16_t* sign; const char16_t* major; const char16_t* minor; };
  static const Coin coins[] = {{u"₺", u"lira", u"kuruş"}, {u"TL", u"lira", u"kuruş"}, {u"TRY", u"lira", u"kuruş"},
                               {u"$", u"dolar", u"sent"}, {u"USD", u"dolar", u"sent"}, {u"€", u"avro", u"sent"},
                               {u"EUR", u"avro", u"sent"}, {u"£", u"sterlin", u"peni"}, {u"GBP", u"sterlin", u"peni"}};
  static const IcuRegex money = Re(
      u"(?:([₺$€£])\\s?(" + kNum + u")(?:\\s+(bin|milyon|milyar|trilyon)(?!\\w))?"
      u"|" + kStart + u"(" + kNum + u")(?:\\s+(bin|milyon|milyar|trilyon))?\\s?(₺|\\$|€|£|(?:TL|TRY|USD|EUR|GBP)(?!\\w)))"
      u"(?:'([" + kLetters + u"]+))?");
  text = money.ReplaceAllFn(text, [&](icu::RegexMatcher& m) {
    const bool before = Matched(m, 1);
    const U sign = Group(m, before ? 1 : 6), number = Group(m, before ? 2 : 4);
    const int32_t scale = before ? 3 : 5;
    const Coin* coin = &coins[0];
    for (const Coin& c : coins) if (sign == U(c.sign)) coin = &c;
    U ending = Matched(m, 7) ? Group(m, 7) : U();
    if (sign == u"TL") ending = AfterLira(ending);
    const int32_t comma = number.indexOf(u',');
    if (Matched(m, scale)) return Number(number) + u" " + Group(m, scale) + u" " + U(coin->major) + ending;
    U out, cents = comma < 0 ? U() : U(number, comma + 1);
    if (cents.length() == 1) cents += u"0";
    if (cents.length() > 2) return Number(number) + u" " + U(coin->major) + ending;
    const U whole = comma < 0 ? number : U(number, 0, comma);
    const bool some = !cents.isEmpty() && cents != u"00";
    if (whole != u"0" || !some) out = Number(whole) + u" " + U(coin->major);
    if (some) {
      if (!out.isEmpty()) out += u" ";
      out += Cardinal(py::IntDigits(cents)) + u" " + U(coin->minor);
    }
    return out + ending;
  });

  // Units, only right after a number.
  static const std::map<U, U> units = {
      {u"km", u"kilometre"}, {u"m", u"metre"},   {u"cm", u"santimetre"}, {u"mm", u"milimetre"}, {u"kg", u"kilogram"}, {u"gr", u"gram"},
      {u"g", u"gram"},       {u"mg", u"miligram"}, {u"lt", u"litre"},    {u"L", u"litre"},      {u"ml", u"mililitre"}, {u"mL", u"mililitre"},
      {u"dk", u"dakika"},    {u"sn", u"saniye"}, {u"sa", u"saat"},       {u"km/sa", u"kilometre"}, {u"km/h", u"kilometre"},
      {u"m²", u"metrekare"}, {u"m2", u"metrekare"}, {u"m³", u"metreküp"}, {u"m3", u"metreküp"}, {u"km²", u"kilometrekare"},
      {u"km2", u"kilometrekare"}, {u"°C", u"derece"}, {u"°F", u"derece fahrenhayt"}, {u"°", u"derece"},
      {u"GB", u"gigabayt"},  {u"MB", u"megabayt"}, {u"KB", u"kilobayt"}, {u"TB", u"terabayt"}, {u"kW", u"kilovat"}, {u"Hz", u"hertz"}};
  static const IcuRegex speed = Re(u"(?<![\\d.,])(" + kNum + u")\\s?km/(?:sa|h|s)(?!\\w)");
  text = speed.ReplaceAllFn(text, [&](icu::RegexMatcher& m) { return u"saatte " + Number(Group(m, 1)) + u" kilometre"; });
  static const IcuRegex unit = Re(u"(\\d)\\s?(km²|km2|km|m²|m³|m2|m3|cm|mm|m|kg|mg|gr|g|lt|ml|mL|L|dk|sn|°\\s?C|°\\s?F|°|GB|MB|KB|TB|kW|Hz)(?:'([" + kLetters + u"]+))?(?![\\w²³])");
  text = unit.ReplaceAllFn(text, [&](icu::RegexMatcher& m) {
    U sign = Group(m, 2);
    sign.findAndReplace(u" ", u"");
    const auto it = units.find(sign);
    return Group(m, 1) + u" " + (it == units.end() ? sign : it->second) + (Matched(m, 3) ? Group(m, 3) : U());
  });

  // A half, and "three in four".
  static const IcuRegex fraction = Re(u"(?<![\\d.,/])(\\d{1,3})\\s?/\\s?(\\d{1,4})(?![\\d/]|[.,]\\d)(?:['’]([a-zçğıöşü]+))?");
  text = fraction.ReplaceAllFn(text, [&](icu::RegexMatcher& m) {
    const std::string a = py::IntDigits(Group(m, 1)), b = py::IntDigits(Group(m, 2));
    const U ending = Matched(m, 3) ? Group(m, 3) : U();
    if (a == "1" && b == "2") return Joined(U(u"yarım"), ending);
    if (b == "7" && a == "24") return Joined(U(u"yirmi dört yedi"), ending);
    return Joined(WithEnding(Cardinal(b), &Ending::in) + u" " + Cardinal(a), ending);
  });

  static const IcuRegex sums = Re(u"(\\d)\\s?([+=×x])\\s?(?=\\d)");
  text = sums.ReplaceAllFn(text, [](icu::RegexMatcher& m) {
    const U sign = Group(m, 2);
    return Group(m, 1) + (sign == u"+" ? U(u" artı ") : sign == u"=" ? U(u" eşittir ") : U(u" çarpı "));
  });

  // Ranges. Two years, or a score, are simply said one after the other.
  static const IcuRegex range = Re(u"(?<![\\w.,-])(" + kNum + u")\\s?[-–]\\s?(" + kNum + u")(?![\\d-])");
  text = range.ReplaceAllFn(text, [&](icu::RegexMatcher& m) {
    const U a = Group(m, 1), b = Group(m, 2);
    const bool plain = a.indexOf(u',') < 0 && b.indexOf(u',') < 0 && a.length() < 9 && b.length() < 9;
    U x = a, y = b;
    x.findAndReplace(u".", u"");
    y.findAndReplace(u".", u"");
    const bool rising = !plain || std::stoi(py::IntDigits(x)) < std::stoi(py::IntDigits(y));
    const bool years = plain && a.length() == 4 && b.length() == 4;
    return a + (rising && !years ? U(u" ila ") : U(u" ")) + b;
  });

  // Ordinals: 2'nci, 3. kat, 19. yüzyıl. A dot before a capital ends the sentence, except before words that are counted.
  static const IcuRegex written = Re(u"(?<![\\w.,])(\\d{1,6})'?(?:[iıuü]nc[iıuü]|nc[iıuü])([" + kLetters + u"]*)(?!\\w)");
  text = written.ReplaceAllFn(text, [&](icu::RegexMatcher& m) { return Ordinal(py::IntDigits(Group(m, 1))) + Group(m, 2); });
  static const IcuRegex dotted = Re(
      u"(?<![\\w.,])(\\d{1,4})\\.(?=\\s+(?:[" + kLetters + u"]|(?:Dünya|Bölüm|Kat|Cadde|Sokak|Gün|Hafta|Lig|Ordu|Levent|Madde|Sınıf|Yıl|Uluslararası|Ulusal|Geleneksel)(?!\\w)))");
  text = dotted.ReplaceAllFn(text, [&](icu::RegexMatcher& m) { return Ordinal(py::IntDigits(Group(m, 1))); });

  // Versions and the like: 2.1 is not a thousand.
  static const IcuRegex pointed = Re(u"(?<![\\d.,])(\\d+(?:\\.\\d+)+)(?![\\d.,]*\\d)");
  static const IcuRegex thousands = Re(u"^[1-9]\\d{0,2}(?:\\.\\d{3})+$");
  text = pointed.ReplaceAllFn(text, [&](icu::RegexMatcher& m) {
    const U parts = Group(m, 1);
    if (!thousands.FindAll(parts).empty()) return parts;
    U out = parts;
    out.findAndReplace(u".", u" nokta ");
    return out;
  });

  // COVID-19, A4, 5G.
  static const IcuRegex mixed = Re(u"(?<=[A-ZÇĞİÖŞÜa-zçğışöü])-?(?=\\d)|(?<=\\d)(?=[A-ZÇĞİÖŞÜa-zçğışöü])");
  text = mixed.ReplaceAll(text, u" ");

  static const IcuRegex number = Re(u"(" + kNum + u")(?:'([" + kLetters + u"]+))?");
  text = number.ReplaceAllFn(text, [&](icu::RegexMatcher& m) {
    const U n = Group(m, 1);
    const bool code = n.length() >= 7 && n.indexOf(u'.') < 0 && n.indexOf(u',') < 0;   // read out, digit by digit
    return Joined(code ? Digits(n) : Number(n), Matched(m, 2) ? Group(m, 2) : U());
  });

  static const IcuRegex letter = Re(u"(?<![\\w'.])([BCÇDFGHJKLMNPQRSŞTVWXYZ])(?![\\w.])");
  return letter.ReplaceAllFn(text, [this](icu::RegexMatcher& m) { return SpellNames(Group(m, 1)); });
}

std::string TurkishNormaliser::operator()(const std::string& input) const {
  U text = FromUtf8(input);
  text.findAndReplace(u"’", u"'");
  static const IcuRegex composed(u"[\\u0300-\\u036f]");
  if (!composed.FindAll(text).empty()) text = py::Nfc(text);

  // Addresses are read out: ad@site.com -> ad et site nokta com.
  static const IcuRegex address = ReI(
      u"(?:https?://)?(?<![\\w.])(?:[\\w.+-]+@)?(?:[\\w-]+\\.)+(?:com|org|net|tr|ca|gov|edu|io|ai|dev|app|co|info)(?:\\.tr)?(?![\\w])/?");
  text = address.ReplaceAllFn(text, [](icu::RegexMatcher& m) {
    U a = Group(m, 0);
    for (const auto& [from, to] : std::vector<std::pair<U, U>>{{u"https://", u""}, {u"http://", u""}, {u"/", u""}, {u"www.", u"ve ve ve nokta "},
                                                               {u"@", u" et "}, {u".", u" nokta "}, {u"-", u" tire "}, {u"_", u" alt çizgi "}}) {
      a.findAndReplace(from, to);
    }
    return a;
  });

  static const std::vector<std::pair<IcuRegex, U>> short_forms = [] {
    std::vector<std::pair<IcuRegex, U>> v;
    const std::pair<const char16_t*, const char16_t*> list[] = {
        {u"Prof\\.", u"Profesör "}, {u"Doç\\.", u"Doçent "}, {u"Dr\\.", u"Doktor "}, {u"Av\\.", u"Avukat "}, {u"Sn\\.", u"Sayın "},
        {u"Öğr\\.", u"Öğretim "}, {u"Gör\\.", u"Görevlisi "}, {u"Müh\\.", u"Mühendis "}, {u"Alb\\.", u"Albay "}, {u"Gen\\.", u"General "},
        {u"Cad\\.", u"Caddesi "}, {u"Cd\\.", u"Caddesi "}, {u"Sok\\.", u"Sokak "}, {u"Sk\\.", u"Sokak "}, {u"Mah\\.", u"Mahallesi "},
        {u"Apt\\.", u"Apartmanı "}, {u"Blv\\.", u"Bulvarı "}, {u"[Nn]o\\s?[:.]\\s?(?=\\d)", u"numara "}, {u"[Tt]el\\s?[:.]\\s?(?=[\\d+(])", u"telefon "},
        {u"A\\.\\s?Ş\\.", u"anonim şirketi "}, {u"Ltd\\.\\s?Şti\\.", u"limitet şirketi "}, {u"Ltd\\.", u"limitet "}, {u"Şti\\.", u"şirketi "},
        {u"M\\.\\s?Ö\\.", u"milattan önce "}, {u"M\\.\\s?S\\.", u"milattan sonra "}, {u"T\\.\\s?C\\.", u"Türkiye Cumhuriyeti "},
        {u"[Öö]rn\\.", u"örneğin "}, {u"bkz\\.", u"bakınız "}, {u"yy\\.", u"yüzyıl "}, {u"yak\\.", u"yaklaşık "}, {u"vd\\.", u"ve diğerleri "}};
    for (const auto& [from, to] : list) v.emplace_back(Re(u"(?<![\\w.])" + U(from) + u"\\s*"), U(to));
    // These also end sentences, and then the dot is still wanted.
    for (const auto& [from, to] : std::initializer_list<std::pair<const char16_t*, const char16_t*>>{
             {u"vb\\.", u"ve benzeri"}, {u"vs\\.", u"vesaire"}, {u"vb", u"ve benzeri"}, {u"vs", u"vesaire"}}) {
      const bool has_dot = U(from).endsWith(U(u"."));
      if (has_dot) v.emplace_back(Re(u"(?<![\\w.])" + U(from) + u"(?=\\s*$|\\s+[A-ZÇĞİÖŞÜ])"), U(to) + u".");
      v.emplace_back(Re(u"(?<![\\w.])" + U(from) + u"(?!\\w)"), U(to));
    }
    return v;
  }();
  for (const auto& [from, to] : short_forms) text = from.ReplaceAll(text, to);

  // II. Dünya Savaşı, XIX. yüzyıl, Bölüm IV.
  static const IcuRegex reign = Re(u"(?<![\\w'.])((?=[IVXLCM]{2,})M{0,3}(?:CM|CD|D?C{0,3})(?:XC|XL|L?X{0,3})(?:IX|IV|V?I{0,3})|[IVX](?=\\.\\s+(?:Dünya|yüzyıl|bölüm|cilt)))(\\.(?=\\s+\\w))?(?![\\w])");
  text = reign.ReplaceAllFn(text, [this](icu::RegexMatcher& m) {
    const U roman = Group(m, 1);
    static const std::set<U> other = {u"CD", u"DC", u"MD", u"CV", u"MC", u"LC", u"XL", u"XXL", u"MI", u"DM", u"MM", u"CC", u"DI", u"LI"};
    if (roman.isEmpty() || (!Matched(m, 2) && other.count(roman))) return Group(m, 0);
    const std::string n = std::to_string(RomanValue(roman));
    return Matched(m, 2) ? Ordinal(n) : Cardinal(n);
  });

  // Words in capitals are words, unless they are short enough to be an acronym in a sentence that has small letters.
  bool small = false;
  for (int32_t i = 0; i < text.length(); i = text.moveIndex32(i, 1)) small = small || u_islower(text.char32At(i));
  static const IcuRegex caps = Re(u"(?<![\\w])([A-ZÇĞİÖŞÜÂÎÛ]{2,})(?![\\w])");
  static const std::set<U> spelled = {u"TBMM", u"THY", u"TL", u"PTT", u"TRT", u"KDV", u"ÖTV", u"SGK", u"TCDD", u"IBAN", u"ABD", u"AB", u"BM", u"CEO", u"USB", u"HTTP", u"HTML", u"USD", u"EUR", u"GBP", u"TRY", u"ODTÜ", u"BDDK", u"TCMB", u"ÖSYM", u"KPSS"};
  text = caps.ReplaceAllFn(text, [small](icu::RegexMatcher& m) {
    const U word = Group(m, 1);
    if (word == u"IBAN" || word == u"İBAN") return U(u"iban");
    if (spelled.count(word)) return word;
    if (SaidAsWords().count(word)) return Calm(word);
    static const std::set<U> stressed = {u"ÇOK", u"HİÇ", u"VE", u"BU", u"ŞU", u"NE", u"EN", u"HER", u"TEK", u"YENİ", u"ACİL", u"EVET", u"YOK", u"VAR", u"ASLA", u"TÜM", u"SON", u"BEN", u"SEN", u"BİZ", u"SİZ", u"ÖYLE", u"DAHA", u"BİR", u"İLE", u"İÇİN"};
    if (stressed.count(word)) return Calm(word);
    bool vowel = false;
    for (int32_t i = 0; i < word.length(); ++i) vowel = vowel || IsVowel(word.charAt(i));
    return vowel && (!small || word.length() >= 5) ? Calm(word) : word;
  });
  return LightNormaliser::operator()(ToUtf8(Trim(text)));
}

}

namespace normaliser::light {
std::unique_ptr<Normaliser> MakeTurkishNormaliser() { return std::make_unique<turkish::TurkishNormaliser>(); }
}
