#pragma once

#include <string>
#include <vector>

#include "sherpa-onnx/c-api/c-api.h"
#include "wheeltec_voice_offline/audio_io.hpp"

namespace wheeltec_voice_offline {

// Not thread-safe: callers must serialize Synthesize().
class TtsEngine : public SpeechSynth {
 public:
  struct Options {
    std::string model_dir;
    std::string model;    // empty -> <model_dir>/model.onnx, or the single *.onnx in model_dir
    std::string tokens;   // empty -> <model_dir>/tokens.txt
    std::string lexicon;  // empty -> <model_dir>/lexicon.txt
    std::string dict_dir; // optional; empty -> <model_dir>/dict if it exists
    float noise_scale{0.667f};
    float noise_scale_w{0.8f};
    float speed{1.0f};
    int num_threads{2};
    int speaker_id{0};     // multi-speaker models: 0-based speaker id
  };

  explicit TtsEngine(const Options & options);
  ~TtsEngine() override;

  TtsEngine(const TtsEngine &) = delete;
  TtsEngine & operator=(const TtsEngine &) = delete;

  bool ok() const { return tts_ != nullptr; }
  int SampleRate() const { return sample_rate_; }

  std::vector<float> Synthesize(const std::string & text) override;

 private:
  const SherpaOnnxOfflineTts * tts_{nullptr};
  int sample_rate_{0};
  int speaker_id_{0};
};

}  // namespace wheeltec_voice_offline
