#include <gtest/gtest.h>

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include "wheeltec_voice_offline/audio_io.hpp"
#include "wheeltec_voice_offline/greeting_player.hpp"

namespace wvo = wheeltec_voice_offline;

namespace {

class FakeSink : public wvo::AudioSink {
 public:
  bool Play(const float * samples, int32_t n, int /*timeout_ms*/) override {
    last.assign(samples, samples + n);
    ++calls;
    return result;
  }
  void Abort() override {}
  std::vector<float> last;
  int calls{0};
  bool result{true};
};

class FakeSynth : public wvo::SpeechSynth {
 public:
  std::vector<float> Synthesize(const std::string & /*text*/) override {
    ++calls;
    return out;
  }
  std::vector<float> out{0.25f, -0.25f};
  int calls{0};
};

std::string WriteRawPcm(const std::string & name, const std::vector<int16_t> & samples) {
  const std::string path = ::testing::TempDir() + "/" + name;
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  f.write(reinterpret_cast<const char *>(samples.data()),
          static_cast<std::streamsize>(samples.size() * sizeof(int16_t)));
  return path;
}

}

TEST(GreetingPlayer, UsesPcmFileWhenPresent) {
  FakeSink sink;
  FakeSynth synth;
  wvo::GreetingPlayer player(&sink, &synth);
  const auto path = WriteRawPcm("greeting_a.pcm", {0, 16384, -16384});
  EXPECT_TRUE(player.Play(path, "请问有什么指示", 1000));
  EXPECT_EQ(sink.calls, 1);
  EXPECT_EQ(synth.calls, 0);
  ASSERT_EQ(sink.last.size(), 3u);
  EXPECT_FLOAT_EQ(sink.last[1], 0.5f);
}

TEST(GreetingPlayer, FallsBackToTtsWhenFileMissing) {
  FakeSink sink;
  FakeSynth synth;
  wvo::GreetingPlayer player(&sink, &synth);
  EXPECT_TRUE(player.Play(::testing::TempDir() + "/does-not-exist.pcm", "请问有什么指示", 1000));
  EXPECT_EQ(synth.calls, 1);
  EXPECT_EQ(sink.calls, 1);
  ASSERT_EQ(sink.last.size(), 2u);
}

TEST(GreetingPlayer, SkipsWhenBothUnavailable) {
  FakeSink sink;
  FakeSynth synth;
  synth.out.clear();
  wvo::GreetingPlayer player(&sink, &synth);
  EXPECT_FALSE(player.Play(::testing::TempDir() + "/does-not-exist.pcm", "请问有什么指示", 1000));
  EXPECT_EQ(synth.calls, 1);
  EXPECT_EQ(sink.calls, 0);
}

TEST(GreetingPlayer, EmptyFileFallsBackToTts) {
  FakeSink sink;
  FakeSynth synth;
  wvo::GreetingPlayer player(&sink, &synth);
  const auto path = WriteRawPcm("greeting_empty.pcm", {});
  EXPECT_TRUE(player.Play(path, "请问有什么指示", 1000));
  EXPECT_EQ(synth.calls, 1);
}

TEST(GreetingPlayer, SinkFailureReturnsFalse) {
  FakeSink sink;
  sink.result = false;
  FakeSynth synth;
  wvo::GreetingPlayer player(&sink, &synth);
  const auto path = WriteRawPcm("greeting_sink_fail.pcm", {0, 16384});
  EXPECT_FALSE(player.Play(path, "请问有什么指示", 1000));
  EXPECT_EQ(sink.calls, 1);
  EXPECT_EQ(synth.calls, 0);
}

TEST(GreetingPlayer, NullSynthReturnsFalseWhenFileMissing) {
  FakeSink sink;
  wvo::GreetingPlayer player(&sink, nullptr);
  EXPECT_FALSE(player.Play(::testing::TempDir() + "/does-not-exist.pcm", "请问有什么指示", 1000));
  EXPECT_EQ(sink.calls, 0);
}

TEST(GreetingPlayer, EmptyFallbackTextSkipsSynth) {
  FakeSink sink;
  FakeSynth synth;
  wvo::GreetingPlayer player(&sink, &synth);
  EXPECT_FALSE(player.Play(::testing::TempDir() + "/does-not-exist.pcm", "", 1000));
  EXPECT_EQ(synth.calls, 0);
  EXPECT_EQ(sink.calls, 0);
}
