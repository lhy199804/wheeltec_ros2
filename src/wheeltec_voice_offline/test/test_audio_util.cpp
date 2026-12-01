#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <cstddef>
#include <vector>

#include "wheeltec_voice_offline/audio_util.hpp"

namespace wvo = wheeltec_voice_offline;

TEST(AudioUtil, Int16ToFloat) {
  const std::vector<int16_t> in{0, 32767, -32768};
  const auto out = wvo::Int16ToFloat(in.data(), in.size());
  ASSERT_EQ(out.size(), 3u);
  EXPECT_FLOAT_EQ(out[0], 0.0f);
  EXPECT_NEAR(out[1], 0.99997f, 1e-4f);
  EXPECT_FLOAT_EQ(out[2], -1.0f);
}

TEST(AudioUtil, FloatToInt16Clamps) {
  const std::vector<float> in{0.0f, 1.5f, -1.5f, 0.5f};
  const auto out = wvo::FloatToInt16(in.data(), in.size());
  ASSERT_EQ(out.size(), 4u);
  EXPECT_EQ(out[0], 0);
  EXPECT_EQ(out[1], 32767);
  EXPECT_EQ(out[2], -32767);
  EXPECT_NEAR(out[3], 16383, 1);
}

TEST(AudioUtil, ResampleIdentityKeepsSamples) {
  std::vector<float> in(1600, 0.25f);
  const auto out = wvo::ResampleLinear(in.data(), in.size(), 16000, 16000);
  ASSERT_EQ(out.size(), in.size());
  for (const float v : out) {
    EXPECT_FLOAT_EQ(v, 0.25f);
  }
}

TEST(AudioUtil, Resample24kTo16kPreservesTone) {
  constexpr int kInRate = 24000;
  constexpr int kOutRate = 16000;
  constexpr int kSeconds = 1;
  std::vector<float> in(kInRate * kSeconds);
  for (int i = 0; i < kInRate; ++i) {
    in[i] = 0.5f * std::sin(2.0f * 3.14159265f * 440.0f * i / kInRate);
  }

  const auto out = wvo::ResampleLinear(in.data(), in.size(), kInRate, kOutRate);
  EXPECT_NEAR(static_cast<int>(out.size()), kOutRate * kSeconds, 64);

  int zero_crossings = 0;
  for (std::size_t i = 1; i < out.size(); ++i) {
    if (out[i - 1] < 0.0f && out[i] >= 0.0f) {
      ++zero_crossings;
    }
  }
  EXPECT_NEAR(zero_crossings, 440, 20);
}

TEST(AudioUtil, Resample48kTo16kLength) {
  std::vector<float> in(48000, 0.1f);
  const auto out = wvo::ResampleLinear(in.data(), in.size(), 48000, 16000);
  EXPECT_NEAR(static_cast<int>(out.size()), 16000, 64);
}

TEST(AudioUtil, ResampleRejectsInvalidInput) {
  std::vector<float> in(100, 0.0f);
  EXPECT_TRUE(wvo::ResampleLinear(in.data(), in.size(), 0, 16000).empty());
  EXPECT_TRUE(wvo::ResampleLinear(in.data(), in.size(), 24000, -1).empty());
  EXPECT_TRUE(wvo::ResampleLinear(nullptr, 10, 24000, 16000).empty());
  EXPECT_TRUE(wvo::ResampleLinear(in.data(), 0, 24000, 16000).empty());
}
