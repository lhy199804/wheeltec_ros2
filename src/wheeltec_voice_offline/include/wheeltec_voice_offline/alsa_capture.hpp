#pragma once

#include <cstdint>
#include <string>

#include <alsa/asoundlib.h>

namespace wheeltec_voice_offline {

class AlsaCapture {
 public:
  explicit AlsaCapture(std::string device, int sample_rate = 16000, int channels = 1);
  ~AlsaCapture();

  AlsaCapture(const AlsaCapture &) = delete;
  AlsaCapture & operator=(const AlsaCapture &) = delete;

  // Opens the device with up to 10 attempts and increasing backoff.
  bool Open();
  void Close();
  bool is_open() const { return handle_ != nullptr; }

  // Blocking read of `frames` frames of S16LE. Returns frames read,
  // 0 after a recovered xrun, or -1 on unrecoverable error.
  int Read(int16_t * buffer, int frames);

 private:
  std::string device_;
  int sample_rate_;
  int channels_;
  snd_pcm_t * handle_{nullptr};
};

}  // namespace wheeltec_voice_offline
