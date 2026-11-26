#include <gtest/gtest.h>

#include <cstdint>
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
