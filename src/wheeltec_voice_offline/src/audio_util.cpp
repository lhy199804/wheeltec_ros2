#include "wheeltec_voice_offline/audio_util.hpp"

#include <algorithm>

namespace wheeltec_voice_offline {

std::vector<float> Int16ToFloat(const int16_t * data, std::size_t n) {
  std::vector<float> out(n);
  for (std::size_t i = 0; i < n; ++i) {
    out[i] = static_cast<float>(data[i]) / 32768.0f;
  }
  return out;
}

std::vector<int16_t> FloatToInt16(const float * data, std::size_t n) {
  std::vector<int16_t> out(n);
  for (std::size_t i = 0; i < n; ++i) {
    const float v = std::max(-1.0f, std::min(1.0f, data[i]));
    out[i] = static_cast<int16_t>(v * 32767.0f);
  }
  return out;
}

}  // namespace wheeltec_voice_offline
