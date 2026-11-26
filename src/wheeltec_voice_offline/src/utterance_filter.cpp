#include "wheeltec_voice_offline/utterance_filter.hpp"

#include <cstddef>
#include <cstdint>

namespace wheeltec_voice_offline {
namespace {

char32_t NextCodepoint(const std::string & s, std::size_t & i) {
  const auto b0 = static_cast<unsigned char>(s[i]);
  if (b0 < 0x80) {
    ++i;
    return b0;
  }
  const std::size_t len = (b0 >> 5) == 0x6 ? 2 : (b0 >> 4) == 0xE ? 3 : 4;
  if (i + len > s.size()) {
    ++i;
    return 0xFFFD;
  }
  char32_t cp = len == 2 ? (b0 & 0x1F) : len == 3 ? (b0 & 0x0F) : (b0 & 0x07);
  for (std::size_t k = 1; k < len; ++k) {
    cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
  }
  i += len;
  return cp;
}

void AppendUtf8(std::string & out, char32_t cp) {
  if (cp < 0x80) {
    out.push_back(static_cast<char>(cp));
  } else if (cp < 0x800) {
    out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

bool IsDroppable(char32_t cp) {
  if (cp <= 0x7F) {
    return cp <= 0x20 ||                      // control chars / spaces
           (cp >= 0x21 && cp <= 0x2F) ||      // ! " # $ % & ' ( ) * + , - . /
           (cp >= 0x3A && cp <= 0x40) ||      // : ; < = > ? @
           (cp >= 0x5B && cp <= 0x60) ||      // [ \ ] ^ _ `
           (cp >= 0x7B && cp <= 0x7E);        // { | } ~
  }
  return cp == 0xFFFD ||                      // replacement char from malformed UTF-8
         (cp >= 0x3000 && cp <= 0x303F) ||    // CJK symbols / punctuation
         (cp >= 0xFF00 && cp <= 0xFF0F) ||
         (cp >= 0xFF1A && cp <= 0xFF20) ||
         (cp >= 0xFF3B && cp <= 0xFF40) ||
         (cp >= 0xFF5B && cp <= 0xFF65) ||    // fullwidth brackets / halfwidth CJK punct
         cp == 0x2018 || cp == 0x2019 || cp == 0x201C || cp == 0x201D ||
         cp == 0x2026 || cp == 0x2014 || cp == 0x00B7;
}

void RemoveAll(std::string & s, const std::string & needle) {
  if (needle.empty()) {
    return;
  }
  std::size_t pos = 0;
  while ((pos = s.find(needle, pos)) != std::string::npos) {
    s.erase(pos, needle.size());
  }
}

}  // namespace

std::string NormalizeUtterance(const std::string & text,
                               const std::vector<std::string> & wake_words) {
  std::string stripped;
  std::size_t i = 0;
  while (i < text.size()) {
    const char32_t cp = NextCodepoint(text, i);
    if (!IsDroppable(cp)) {
      AppendUtf8(stripped, cp);
    }
  }
  for (const auto & word : wake_words) {
    std::string normalized_word;
    std::size_t j = 0;
    while (j < word.size()) {
      const char32_t cp = NextCodepoint(word, j);
      if (!IsDroppable(cp)) {
        AppendUtf8(normalized_word, cp);
      }
    }
    RemoveAll(stripped, normalized_word);
  }
  return stripped;
}

bool IsWakeWordOnly(const std::string & text, const std::vector<std::string> & wake_words) {
  return NormalizeUtterance(text, wake_words).empty();
}

}  // namespace wheeltec_voice_offline
