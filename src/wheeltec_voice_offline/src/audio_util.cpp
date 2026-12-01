#include "wheeltec_voice_offline/audio_util.hpp"

#include <algorithm>
#include <limits>

#include "sherpa-onnx/c-api/c-api.h"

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

std::vector<float> ResampleLinear(const float * data, std::size_t n,
                                  int sample_rate_in, int sample_rate_out) {
  if (data == nullptr || n == 0 || sample_rate_in <= 0 || sample_rate_out <= 0 ||
      n > static_cast<std::size_t>(std::numeric_limits<int32_t>::max())) {
    return {};
  }
  if (sample_rate_in == sample_rate_out) {
    return std::vector<float>(data, data + n);
  }

  const SherpaOnnxLinearResampler * resampler =
      SherpaOnnxCreateLinearResampler(sample_rate_in, sample_rate_out, 0, 0);
  if (resampler == nullptr) {
    return {};
  }

  std::vector<float> out;
  auto append = [&out](const SherpaOnnxResampleOut * chunk) {
    if (chunk != nullptr) {
      if (chunk->samples != nullptr && chunk->n > 0) {
        out.insert(out.end(), chunk->samples, chunk->samples + chunk->n);
      }
      SherpaOnnxLinearResamplerResampleFree(chunk);
    }
  };
  append(SherpaOnnxLinearResamplerResample(
      resampler, data, static_cast<int32_t>(n), 0));
  append(SherpaOnnxLinearResamplerResample(resampler, nullptr, 0, 1));
  SherpaOnnxDestroyLinearResampler(resampler);
  return out;
}

}  // namespace wheeltec_voice_offline
