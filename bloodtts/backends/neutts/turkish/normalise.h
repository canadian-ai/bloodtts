// Modified by Canadian AI Solutions Inc. for BloodTTS, 2026: this file is an addition to Neuphonic's NeuTTS runtime.
#pragma once

#include "normaliser/base/LightNormaliser.h"

namespace normaliser::turkish {

/// Writes Turkish text the way it is said: "saat 9'da" -> "saat dokuzda", "12,50 TL" -> "on iki lira elli kuruş".
class TurkishNormaliser : public LightNormaliser {
 public:
  TurkishNormaliser();
  std::string operator()(const std::string& input) const override;

 protected:
  icu::UnicodeString Cardinal(const std::string& n) const override;
  icu::UnicodeString Ordinal(const std::string& n) const override;
  icu::UnicodeString DigitWord(const icu::UnicodeString& d) const override;
  icu::UnicodeString ExpandNumbers(const icu::UnicodeString& text) const override;
  icu::UnicodeString Speller(const icu::UnicodeString& input) const override;

 private:
  icu::UnicodeString Number(const icu::UnicodeString& written) const;
};

}
