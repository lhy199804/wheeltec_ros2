#pragma once

#include <string>
#include <vector>

namespace wheeltec_voice_offline {

// Removes the given wake words, whitespace and punctuation; keeps CJK, letters, digits.
std::string NormalizeUtterance(const std::string & text,
                               const std::vector<std::string> & wake_words = {});

// True when the utterance carries no content besides wake words / punctuation.
bool IsWakeWordOnly(const std::string & text, const std::vector<std::string> & wake_words);

}  // namespace wheeltec_voice_offline
