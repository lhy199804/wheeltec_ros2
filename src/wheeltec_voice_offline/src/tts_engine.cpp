#include "wheeltec_voice_offline/tts_engine.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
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
  std::error_code iter_ec;
  std::filesystem::directory_iterator it(model_dir, iter_ec);
  const std::filesystem::directory_iterator end;
  for (; !iter_ec && it != end; it.increment(iter_ec)) {
    std::error_code file_ec;
    if (it->is_regular_file(file_ec) && !file_ec && it->path().extension() == ".onnx") {
      candidates.push_back(it->path().string());
    }
  }
  if (!iter_ec && candidates.size() == 1) {
    return candidates.front();
  }
  std::fprintf(stderr, "TtsEngine: cannot resolve model .onnx in %s\n", model_dir.c_str());
  if (iter_ec) {
    std::fprintf(stderr, "  traversal error: %s\n", iter_ec.message().c_str());
  }
  for (const auto & c : candidates) {
    std::fprintf(stderr, "  candidate: %s\n", c.c_str());
  }
  return {};
}

}  // namespace

TtsEngine::TtsEngine(const Options & options) {
  speaker_id_ = options.speaker_id;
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
  // dict_dir is an unused legacy field in the sherpa-onnx VITS config; pass it
  // only when explicitly requested or when the conventional directory exists.
  std::string dict_dir = options.dict_dir;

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
  if (missing) {
    std::fprintf(stderr, "TtsEngine: model_dir=%s\n", options.model_dir.c_str());
    return;
  }

  if (dict_dir.empty()) {
    const std::string default_dict = base_dir + "/dict";
    if (std::filesystem::is_directory(default_dict, ec)) {
      dict_dir = default_dict;
    }
  }

  SherpaOnnxOfflineTtsConfig config;
  std::memset(&config, 0, sizeof(config));
  config.model.vits.model = model.c_str();
  config.model.vits.tokens = tokens.c_str();
  config.model.vits.lexicon = lexicon.c_str();
  config.model.vits.dict_dir = dict_dir.c_str();  // empty string -> unused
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
  if (tts_ != nullptr) {
    const int32_t num_speakers = SherpaOnnxOfflineTtsNumSpeakers(tts_);
    if (speaker_id_ < 0 || speaker_id_ >= num_speakers) {
      std::fprintf(stderr,
                   "TtsEngine: speaker_id %d out of range [0, %d) for this model\n",
                   speaker_id_, num_speakers);
      SherpaOnnxDestroyOfflineTts(tts_);
      tts_ = nullptr;
      sample_rate_ = 0;
    }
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
  config.sid = speaker_id_;

  const SherpaOnnxGeneratedAudio * audio =
      SherpaOnnxOfflineTtsGenerateWithConfig(tts_, text.c_str(), &config, nullptr, nullptr);
  std::unique_ptr<const SherpaOnnxGeneratedAudio,
                  void (*)(const SherpaOnnxGeneratedAudio *)>
      guard(audio, &SherpaOnnxDestroyOfflineTtsGeneratedAudio);
  if (audio == nullptr || audio->samples == nullptr || audio->n <= 0) {
    std::fprintf(stderr, "TtsEngine: synthesis failed for: %s\n", text.c_str());
    return {};
  }
  return std::vector<float>(audio->samples, audio->samples + audio->n);
}

}  // namespace wheeltec_voice_offline
