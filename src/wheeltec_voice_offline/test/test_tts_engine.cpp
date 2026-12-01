#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "wheeltec_voice_offline/tts_engine.hpp"

namespace fs = std::filesystem;
namespace wvo = wheeltec_voice_offline;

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

// Placeholder model files: enough for path validation, but sherpa-onnx is
// never asked to load them when an expected file is missing.
void TouchZipVoicePlaceholders(const fs::path & dir) {
  Touch(dir / "encoder.int8.onnx");
  Touch(dir / "decoder.int8.onnx");
  Touch(dir / "vocos_24khz.onnx");
  Touch(dir / "tokens.txt");
  Touch(dir / "lexicon.txt");
}

void WriteReferenceWav(const fs::path & path) {
  std::vector<float> samples(1600, 0.0f);
  ASSERT_EQ(SherpaOnnxWriteWave(samples.data(), static_cast<int32_t>(samples.size()),
                                16000, path.c_str()),
            1);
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

TEST(TtsModelType, DetectsFromDirectoryContents) {
  TempDir vits_dir;
  EXPECT_EQ(wvo::DetectTtsModelType(vits_dir.path().string()), wvo::TtsModelType::kVits);
  Touch(vits_dir.path() / "model.onnx");
  EXPECT_EQ(wvo::DetectTtsModelType(vits_dir.path().string()), wvo::TtsModelType::kVits);

  TempDir zip_dir;
  Touch(zip_dir.path() / "encoder.int8.onnx");
  Touch(zip_dir.path() / "decoder.int8.onnx");
  EXPECT_EQ(wvo::DetectTtsModelType(zip_dir.path().string()), wvo::TtsModelType::kZipVoice);

  TempDir fp32_dir;
  Touch(fp32_dir.path() / "encoder.onnx");
  Touch(fp32_dir.path() / "decoder.onnx");
  EXPECT_EQ(wvo::DetectTtsModelType(fp32_dir.path().string()), wvo::TtsModelType::kZipVoice);
}

TEST(TtsModelType, Names) {
  EXPECT_STREQ(wvo::TtsModelTypeName(wvo::TtsModelType::kAuto), "auto");
  EXPECT_STREQ(wvo::TtsModelTypeName(wvo::TtsModelType::kVits), "vits");
  EXPECT_STREQ(wvo::TtsModelTypeName(wvo::TtsModelType::kZipVoice), "zipvoice");
}

TEST(TtsEngine, ZipVoiceMissingVocoderIsNotOk) {
  TempDir dir;
  TouchZipVoicePlaceholders(dir.path());
  WriteReferenceWav(dir.path() / "ref.wav");
  std::ofstream(dir.path() / "ref.txt") << "测试参考文本";

  wvo::TtsEngine::Options options;
  options.model_dir = dir.path().string();
  options.model_type = wvo::TtsModelType::kZipVoice;
  options.vocoder = (dir.path() / "missing_vocoder.onnx").string();
  options.reference_wav = (dir.path() / "ref.wav").string();
  wvo::TtsEngine tts(options);
  EXPECT_FALSE(tts.ok());
  EXPECT_EQ(tts.SampleRate(), 0);
  EXPECT_EQ(tts.ModelSampleRate(), 0);
}

TEST(TtsEngine, ZipVoiceMissingReferenceWavIsNotOk) {
  TempDir dir;
  TouchZipVoicePlaceholders(dir.path());

  wvo::TtsEngine::Options options;
  options.model_dir = dir.path().string();
  options.model_type = wvo::TtsModelType::kZipVoice;
  options.reference_wav = (dir.path() / "missing.wav").string();
  options.reference_text = "测试参考文本";
  wvo::TtsEngine tts(options);
  EXPECT_FALSE(tts.ok());
  EXPECT_EQ(tts.SampleRate(), 0);
}

TEST(TtsEngine, ZipVoiceMissingReferenceTextIsNotOk) {
  TempDir dir;
  TouchZipVoicePlaceholders(dir.path());
  WriteReferenceWav(dir.path() / "ref.wav");

  wvo::TtsEngine::Options options;
  options.model_dir = dir.path().string();
  options.model_type = wvo::TtsModelType::kZipVoice;
  options.reference_wav = (dir.path() / "ref.wav").string();
  wvo::TtsEngine tts(options);
  EXPECT_FALSE(tts.ok());
  EXPECT_EQ(tts.SampleRate(), 0);
}
