#pragma once

#include <cstdint>
#include <string>

#include "sherpa-onnx/c-api/c-api.h"

namespace wheeltec_voice_offline {

struct AsrEndpointRules {
  float rule1_min_trailing_silence{0.8f};
  float rule2_min_trailing_silence{1.6f};
  float rule3_min_utterance_length{20.0f};
};

// Not thread-safe: callers must serialize Accept/PartialText/Reset.
class AsrEngine {
 public:
  struct Options {
    std::string model_dir;
    std::string encoder;  // empty -> <model_dir>/encoder-epoch-99-avg-1.int8.onnx
    std::string decoder;  // empty -> <model_dir>/decoder-epoch-99-avg-1.int8.onnx
    std::string joiner;   // empty -> <model_dir>/joiner-epoch-99-avg-1.int8.onnx
    std::string tokens;   // empty -> <model_dir>/tokens.txt
    int num_threads{2};
    AsrEndpointRules rules;
  };

  explicit AsrEngine(const Options & options);
  ~AsrEngine();

  AsrEngine(const AsrEngine &) = delete;
  AsrEngine & operator=(const AsrEngine &) = delete;

  bool ok() const { return recognizer_ != nullptr && stream_ != nullptr; }

  // Feeds 16 kHz mono samples. Returns the final utterance text when an
  // endpoint is detected (the stream is reset automatically), otherwise "".
  std::string Accept(const float * samples, int32_t n);

  std::string PartialText() const;
  void Reset();

 private:
  void PrimeLeftPadding();

  Options options_;
  std::string encoder_path_;
  std::string decoder_path_;
  std::string joiner_path_;
  std::string tokens_path_;
  const SherpaOnnxOnlineRecognizer * recognizer_{nullptr};
  const SherpaOnnxOnlineStream * stream_{nullptr};
};

}  // namespace wheeltec_voice_offline
