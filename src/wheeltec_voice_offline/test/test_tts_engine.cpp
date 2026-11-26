#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

#include "wheeltec_voice_offline/tts_engine.hpp"

namespace fs = std::filesystem;

namespace {

// Unique temporary directory removed on destruction.
class TempDir {
 public:
  TempDir() {
    const auto stamp =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path_ = fs::temp_directory_path() /
            ("wheeltec_voice_offline_tts_" + std::to_string(stamp));
    fs::create_directories(path_);
  }
  ~TempDir() {
    std::error_code ec;
    fs::remove_all(path_, ec);
  }
  const fs::path & path() const { return path_; }

 private:
  fs::path path_;
};

void Touch(const fs::path & path) {
  std::ofstream file(path);
}

}  // namespace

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

// Multiple *.onnx candidates are rejected before sherpa-onnx is asked to load
// anything, so placeholder (empty) files are safe here.
TEST(TtsEngine, MultipleOnnxCandidatesAreRejected) {
  TempDir dir;
  Touch(dir.path() / "a.onnx");
  Touch(dir.path() / "b.onnx");
  Touch(dir.path() / "tokens.txt");
  Touch(dir.path() / "lexicon.txt");

  wheeltec_voice_offline::TtsEngine::Options options;
  options.model_dir = dir.path().string();
  wheeltec_voice_offline::TtsEngine tts(options);
  EXPECT_FALSE(tts.ok());
  EXPECT_EQ(tts.SampleRate(), 0);
  EXPECT_TRUE(tts.Synthesize("hello").empty());
}
