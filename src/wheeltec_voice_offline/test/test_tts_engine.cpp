#include <gtest/gtest.h>

#include "wheeltec_voice_offline/tts_engine.hpp"

TEST(TtsEngine, EmptyOptionsAreNotOk) {
  wheeltec_voice_offline::TtsEngine::Options options;
  wheeltec_voice_offline::TtsEngine tts(options);
  EXPECT_FALSE(tts.ok());
  EXPECT_EQ(tts.SampleRate(), 0);
  EXPECT_TRUE(tts.Synthesize("hello").empty());
}

TEST(TtsEngine, MissingModelDirIsNotOk) {
  wheeltec_voice_offline::TtsEngine::Options options;
  options.model_dir = "/nonexistent/wheeltec_voice_offline/tts";
  wheeltec_voice_offline::TtsEngine tts(options);
  EXPECT_FALSE(tts.ok());
  EXPECT_TRUE(tts.Synthesize("hello").empty());
}
