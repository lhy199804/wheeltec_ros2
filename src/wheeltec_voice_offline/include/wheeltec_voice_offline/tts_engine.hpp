#pragma once

#include <string>
#include <vector>

#include "sherpa-onnx/c-api/c-api.h"
#include "wheeltec_voice_offline/audio_io.hpp"

namespace wheeltec_voice_offline {

enum class TtsModelType { kAuto, kVits, kZipVoice };

const char * TtsModelTypeName(TtsModelType type);

// Inspects model_dir for ZipVoice encoder/decoder files; anything else is VITS.
TtsModelType DetectTtsModelType(const std::string & model_dir);

// Not thread-safe: callers must serialize Synthesize().
class TtsEngine : public SpeechSynth {
 public:
  struct Options {
    std::string model_dir;
    std::string model;    // VITS: empty -> <model_dir>/model.onnx, or the single *.onnx
    std::string tokens;   // empty -> <model_dir>/tokens.txt
    std::string lexicon;  // empty -> <model_dir>/lexicon.txt
    std::string dict_dir; // VITS only; empty -> <model_dir>/dict if it exists
    float noise_scale{0.667f};    // VITS only
    float noise_scale_w{0.8f};    // VITS only
    float speed{1.0f};
    int num_threads{2};
    int speaker_id{0};     // VITS multi-speaker models: 0-based speaker id

    TtsModelType model_type{TtsModelType::kAuto};
    std::string encoder;   // ZipVoice
    std::string decoder;   // ZipVoice
    std::string vocoder;   // ZipVoice
    std::string reference_wav;
    std::string reference_text;  // empty -> sibling .txt of reference_wav
    int num_steps{4};
    float guidance_scale{2.0f};
    float target_rms{0.2f};
    float feat_scale{0.1f};
    float t_shift{0.5f};
    bool debug{false};
  };

  explicit TtsEngine(const Options & options);
  ~TtsEngine() override;

  TtsEngine(const TtsEngine &) = delete;
  TtsEngine & operator=(const TtsEngine &) = delete;

  bool ok() const { return tts_ != nullptr; }
  // Output rate is always 16 kHz: non-16 kHz models are resampled in Synthesize().
  int SampleRate() const { return tts_ != nullptr ? 16000 : 0; }
  int ModelSampleRate() const { return model_sample_rate_; }

  std::vector<float> Synthesize(const std::string & text) override;

 private:
  const SherpaOnnxOfflineTts * tts_{nullptr};
  TtsModelType model_type_{TtsModelType::kVits};
  int model_sample_rate_{0};
  int speaker_id_{0};
  float speed_{1.0f};
  int num_steps_{4};
  std::vector<float> reference_audio_;
  int reference_sample_rate_{0};
  std::string reference_text_;
};

}  // namespace wheeltec_voice_offline
