#include "wheeltec_voice_offline/tts_engine.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace wheeltec_voice_offline {
namespace {

std::string ResolveModelPath(const std::string & model_dir) {
  const std::string default_path = model_dir + "/model.onnx";
  std::error_code ec;
  if (std::filesystem::is_regular_file(default_path, ec)) {
    return default_path;
  }
  std::vector<std::string> candidates;
  for (const auto & entry : std::filesystem::directory_iterator(model_dir, ec)) {
    if (!ec && entry.is_regular_file(ec) && entry.path().extension() == ".onnx") {
      candidates.push_back(entry.path().string());
    }
  }
  if (candidates.size() == 1) {
    return candidates.front();
  }
  std::fprintf(stderr, "TtsEngine: cannot resolve model .onnx in %s\n", model_dir.c_str());
  for (const auto & c : candidates) {
    std::fprintf(stderr, "  candidate: %s\n", c.c_str());
  }
  return {};
}

}  // namespace

TtsEngine::TtsEngine(const Options & options) {
  if (options.model_dir.empty() && options.model.empty()) {
    std::fprintf(stderr, "TtsEngine: model_dir is empty\n");
    return;
  }

  std::string model = options.model;
  if (model.empty()) {
    model = ResolveModelPath(options.model_dir);
    if (model.empty()) {
      return;
    }
  }
  std::string base_dir = options.model_dir;
  if (base_dir.empty()) {
    base_dir = std::filesystem::path(model).parent_path().string();
    if (base_dir.empty()) {
      base_dir = ".";
    }
  }
  const std::string tokens =
      options.tokens.empty() ? base_dir + "/tokens.txt" : options.tokens;
  const std::string lexicon =
      options.lexicon.empty() ? base_dir + "/lexicon.txt" : options.lexicon;
  const std::string dict_dir =
      options.dict_dir.empty() ? base_dir + "/dict" : options.dict_dir;

  bool missing = false;
  auto report_missing = [&missing](const std::string & path, const char * what) {
    if (!missing) {
      std::fprintf(stderr, "TtsEngine: missing model files:\n");
      missing = true;
    }
    std::fprintf(stderr, "  missing %s: %s\n", what, path.c_str());
  };
  std::error_code ec;
  if (!std::filesystem::is_regular_file(model, ec)) {
    report_missing(model, "model");
  }
  if (!std::filesystem::is_regular_file(tokens, ec)) {
    report_missing(tokens, "tokens");
  }
  if (!std::filesystem::is_regular_file(lexicon, ec)) {
    report_missing(lexicon, "lexicon");
  }
  if (!std::filesystem::is_directory(dict_dir, ec)) {
    report_missing(dict_dir, "dict_dir");
  }
  if (missing) {
    std::fprintf(stderr, "TtsEngine: model_dir=%s\n", options.model_dir.c_str());
    return;
  }

  SherpaOnnxOfflineTtsConfig config;
  std::memset(&config, 0, sizeof(config));
  config.model.vits.model = model.c_str();
  config.model.vits.tokens = tokens.c_str();
  config.model.vits.lexicon = lexicon.c_str();
  config.model.vits.dict_dir = dict_dir.c_str();
  config.model.vits.noise_scale = options.noise_scale;
  config.model.vits.noise_scale_w = options.noise_scale_w;
  config.model.vits.length_scale = options.speed > 0.0f ? 1.0f / options.speed : 1.0f;
  config.model.num_threads = options.num_threads;
  config.model.provider = "cpu";
  config.model.debug = 0;
  config.max_num_sentences = 2;

  tts_ = SherpaOnnxCreateOfflineTts(&config);
  if (tts_ == nullptr) {
    std::fprintf(stderr, "TtsEngine: failed to create TTS (model=%s)\n", model.c_str());
    return;
  }
  sample_rate_ = SherpaOnnxOfflineTtsSampleRate(tts_);
  if (sample_rate_ != 16000) {
    std::fprintf(stderr, "TtsEngine: expected 16 kHz output, got %d\n", sample_rate_);
    SherpaOnnxDestroyOfflineTts(tts_);
    tts_ = nullptr;
    sample_rate_ = 0;
  }
}

TtsEngine::~TtsEngine() {
  if (tts_ != nullptr) {
    SherpaOnnxDestroyOfflineTts(tts_);
  }
}

std::vector<float> TtsEngine::Synthesize(const std::string & text) {
  if (tts_ == nullptr || text.empty()) {
    return {};
  }
  SherpaOnnxGenerationConfig config;
  std::memset(&config, 0, sizeof(config));
  config.speed = 1.0f;
  config.silence_scale = 0.2f;

  const SherpaOnnxGeneratedAudio * audio =
      SherpaOnnxOfflineTtsGenerateWithConfig(tts_, text.c_str(), &config, nullptr, nullptr);
  if (audio == nullptr || audio->samples == nullptr || audio->n <= 0) {
    if (audio != nullptr) {
      SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
    }
    std::fprintf(stderr, "TtsEngine: synthesis failed for: %s\n", text.c_str());
    return {};
  }
  std::vector<float> out(audio->samples, audio->samples + audio->n);
  SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
  return out;
}

}  // namespace wheeltec_voice_offline
