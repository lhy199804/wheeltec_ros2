#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace wheeltec_voice_offline {

std::vector<float> Int16ToFloat(const int16_t * data, std::size_t n);
std::vector<int16_t> FloatToInt16(const float * data, std::size_t n);

}  // namespace wheeltec_voice_offline
