#include <gtest/gtest.h>

#include "wheeltec_voice_offline/asr_engine.hpp"

namespace wvo = wheeltec_voice_offline;

TEST(AsrEngine, EmptyOptionsAreNotOk) {
  wvo::AsrEngine::Options options;
  wvo::AsrEngine asr(options);
  EXPECT_FALSE(asr.ok());
  EXPECT_EQ(asr.Accept(nullptr, 0), "");
  EXPECT_EQ(asr.Accept(nullptr, 128), "");
  EXPECT_EQ(asr.PartialText(), "");
  asr.Reset();
}
