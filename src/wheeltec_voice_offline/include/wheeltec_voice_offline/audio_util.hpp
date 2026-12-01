#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace wheeltec_voice_offline {

std::vector<float> Int16ToFloat(const int16_t * data, std::size_t n);
std::vector<int16_t> FloatToInt16(const float * data, std::size_t n);

// Band-limited resampling built on sherpa-onnx's linear resampler. Returns an
// empty vector for empty input or non-positive sample rates.
std::vector<float> ResampleLinear(const float * data, std::size_t n,
                                  int sample_rate_in, int sample_rate_out);

}  // namespace wheeltec_voice_offline
