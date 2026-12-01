#include "wheeltec_voice_offline/asr_engine.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace wheeltec_voice_offline {

AsrEngine::AsrEngine(const Options & options)
    : options_(options),
      encoder_path_(options.encoder.empty()
                        ? options.model_dir + "/encoder-epoch-99-avg-1.int8.onnx"
                        : options.encoder),
      decoder_path_(options.decoder.empty()
                        ? options.model_dir + "/decoder-epoch-99-avg-1.int8.onnx"
                        : options.decoder),
      joiner_path_(options.joiner.empty()
                       ? options.model_dir + "/joiner-epoch-99-avg-1.int8.onnx"
                       : options.joiner),
      tokens_path_(options.tokens.empty() ? options.model_dir + "/tokens.txt" : options.tokens) {
  if (options_.model_dir.empty() && options.encoder.empty()) {
    std::fprintf(stderr, "AsrEngine: model_dir is empty\n");
    return;
  }

  bool missing = false;
  const std::string * paths[] = {&encoder_path_, &decoder_path_, &joiner_path_, &tokens_path_};
  for (const std::string * path : paths) {
    if (!std::filesystem::is_regular_file(*path)) {
      if (!missing) {
        std::fprintf(stderr, "AsrEngine: missing model files:\n");
        missing = true;
      }
      std::fprintf(stderr, "  %s\n", path->c_str());
    }
  }
  if (missing) {
    return;
  }

  SherpaOnnxOnlineRecognizerConfig config;
  std::memset(&config, 0, sizeof(config));
  config.feat_config.sample_rate = 16000;
  config.feat_config.feature_dim = 80;
  config.model_config.transducer.encoder = encoder_path_.c_str();
  config.model_config.transducer.decoder = decoder_path_.c_str();
  config.model_config.transducer.joiner = joiner_path_.c_str();
  config.model_config.tokens = tokens_path_.c_str();
  config.model_config.num_threads = options_.num_threads;
  config.model_config.provider = "cpu";
  config.decoding_method = "greedy_search";
  config.max_active_paths = 4;
  config.enable_endpoint = 1;
  config.rule1_min_trailing_silence = options_.rules.rule1_min_trailing_silence;
  config.rule2_min_trailing_silence = options_.rules.rule2_min_trailing_silence;
  config.rule3_min_utterance_length = options_.rules.rule3_min_utterance_length;

  recognizer_ = SherpaOnnxCreateOnlineRecognizer(&config);
  if (recognizer_ == nullptr) {
    std::fprintf(stderr, "AsrEngine: failed to create recognizer (encoder=%s)\n",
                 encoder_path_.c_str());
    return;
  }
  stream_ = SherpaOnnxCreateOnlineStream(recognizer_);
  if (stream_ == nullptr) {
    std::fprintf(stderr, "AsrEngine: failed to create stream\n");
    SherpaOnnxDestroyOnlineRecognizer(recognizer_);
    recognizer_ = nullptr;
    return;
  }
  PrimeLeftPadding();
}

void AsrEngine::PrimeLeftPadding() {
  // Streaming zipformer needs ~0.5 s of leading silence; without it the tail
  // of the utterance is never decoded (e.g. "今天天气怎么样" -> "今天天").
  constexpr int32_t kSamples = 8000;
  const std::vector<float> silence(kSamples, 0.0f);
  SherpaOnnxOnlineStreamAcceptWaveform(stream_, 16000, silence.data(), kSamples);
  while (SherpaOnnxIsOnlineStreamReady(recognizer_, stream_)) {
    SherpaOnnxDecodeOnlineStream(recognizer_, stream_);
  }
}

AsrEngine::~AsrEngine() {
  if (stream_ != nullptr) {
    SherpaOnnxDestroyOnlineStream(stream_);
  }
  if (recognizer_ != nullptr) {
    SherpaOnnxDestroyOnlineRecognizer(recognizer_);
  }
}

std::string AsrEngine::Accept(const float * samples, int32_t n) {
  if (!ok() || samples == nullptr || n < 0) {
    return "";
  }
  SherpaOnnxOnlineStreamAcceptWaveform(stream_, 16000, samples, n);
  while (SherpaOnnxIsOnlineStreamReady(recognizer_, stream_)) {
    SherpaOnnxDecodeOnlineStream(recognizer_, stream_);
  }
  if (!SherpaOnnxOnlineStreamIsEndpoint(recognizer_, stream_)) {
    return "";
  }
  const SherpaOnnxOnlineRecognizerResult * result =
      SherpaOnnxGetOnlineStreamResult(recognizer_, stream_);
  std::string text;
  if (result != nullptr && result->text != nullptr) {
    text = result->text;
  }
  SherpaOnnxDestroyOnlineRecognizerResult(result);
  SherpaOnnxOnlineStreamReset(recognizer_, stream_);
  return text;
}

std::string AsrEngine::PartialText() const {
  if (!ok()) {
    return "";
  }
  const SherpaOnnxOnlineRecognizerResult * result =
      SherpaOnnxGetOnlineStreamResult(recognizer_, stream_);
  std::string text;
  if (result != nullptr && result->text != nullptr) {
    text = result->text;
  }
  SherpaOnnxDestroyOnlineRecognizerResult(result);
  return text;
}

void AsrEngine::Reset() {
  if (ok()) {
    SherpaOnnxOnlineStreamReset(recognizer_, stream_);
    PrimeLeftPadding();
  }
}

}  // namespace wheeltec_voice_offline
