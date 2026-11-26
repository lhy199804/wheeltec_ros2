#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>

#include <alsa/asoundlib.h>

#include "wheeltec_voice_offline/audio_io.hpp"

namespace wheeltec_voice_offline {

// Play() must not be called concurrently; Abort() is safe from any thread.
// Close() must not race an in-flight Play(); call it after Play() returns.
class AlsaPlayback : public AudioSink {
 public:
  explicit AlsaPlayback(std::string device, int sample_rate = 16000, int channels = 1);
  ~AlsaPlayback() override;

  AlsaPlayback(const AlsaPlayback &) = delete;
  AlsaPlayback & operator=(const AlsaPlayback &) = delete;

  bool Open();
  void Close();
  bool is_open() const { return handle_ != nullptr; }

  bool Play(const float * samples, int32_t n, int timeout_ms) override;
  void Abort() override;

  // Clears a pending Abort(). Call before starting a new utterance.
  void ResetAbort();

 private:
  bool OpenUntil(std::chrono::steady_clock::time_point deadline);
  bool WriteAll(const int16_t * data, int32_t frames,
                std::chrono::steady_clock::time_point deadline, bool has_deadline);

  std::string device_;
  int sample_rate_;
  int channels_;
  snd_pcm_t * handle_{nullptr};
  std::atomic<bool> abort_{false};
};

}  // namespace wheeltec_voice_offline
