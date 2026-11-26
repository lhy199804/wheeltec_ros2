#include "wheeltec_voice_offline/alsa_capture.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>
#include <utility>

namespace wheeltec_voice_offline {

AlsaCapture::AlsaCapture(std::string device, int sample_rate, int channels)
    : device_(std::move(device)), sample_rate_(sample_rate), channels_(channels) {}

AlsaCapture::~AlsaCapture() { Close(); }

bool AlsaCapture::Open() {
  if (handle_ != nullptr) {
    return true;
  }
  if (channels_ != 1) {
    std::fprintf(stderr, "capture requires mono, got %d channels\n", channels_);
    return false;
  }
  constexpr int kAttempts = 10;
  int err = 0;
  for (int attempt = 0; attempt < kAttempts; ++attempt) {
    err = snd_pcm_open(&handle_, device_.c_str(), SND_PCM_STREAM_CAPTURE, 0);
    if (err == 0) {
      break;
    }
    std::fprintf(stderr, "snd_pcm_open(%s) attempt %d failed: %s\n", device_.c_str(), attempt + 1,
                 snd_strerror(err));
    handle_ = nullptr;
    const int delay_ms = std::min(1000, 200 * (attempt + 1));
    std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
  }
  if (handle_ == nullptr) {
    std::fprintf(stderr, "cannot open capture device %s\n", device_.c_str());
    return false;
  }

  snd_pcm_hw_params_t * params = nullptr;
  snd_pcm_hw_params_alloca(&params);
  snd_pcm_hw_params_any(handle_, params);
  unsigned int rate = static_cast<unsigned int>(sample_rate_);
  err = snd_pcm_hw_params_set_access(handle_, params, SND_PCM_ACCESS_RW_INTERLEAVED);
  if (err < 0) {
    std::fprintf(stderr, "capture set_access failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  err = snd_pcm_hw_params_set_format(handle_, params, SND_PCM_FORMAT_S16_LE);
  if (err < 0) {
    std::fprintf(stderr, "capture set_format failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  err = snd_pcm_hw_params_set_channels(handle_, params, channels_);
  if (err < 0) {
    std::fprintf(stderr, "capture set_channels failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  err = snd_pcm_hw_params_set_rate_near(handle_, params, &rate, 0);
  if (err < 0) {
    std::fprintf(stderr, "capture set_rate failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  if (static_cast<int>(rate) != sample_rate_) {
    std::fprintf(stderr, "capture device %s does not support %d Hz (got %u Hz)\n",
                 device_.c_str(), sample_rate_, rate);
    Close();
    return false;
  }
  sample_rate_ = static_cast<int>(rate);

  unsigned int buffer_time = 500000;  // 500 ms
  snd_pcm_hw_params_set_buffer_time_near(handle_, params, &buffer_time, 0);
  unsigned int period_time = buffer_time / 4;
  snd_pcm_hw_params_set_period_time_near(handle_, params, &period_time, 0);

  err = snd_pcm_hw_params(handle_, params);
  if (err < 0) {
    std::fprintf(stderr, "snd_pcm_hw_params failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  err = snd_pcm_prepare(handle_);
  if (err < 0) {
    std::fprintf(stderr, "capture prepare failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  std::fprintf(stderr, "capture opened %s at %d Hz\n", device_.c_str(), sample_rate_);
  return true;
}

void AlsaCapture::Close() {
  if (handle_ != nullptr) {
    snd_pcm_drop(handle_);
    snd_pcm_close(handle_);
    handle_ = nullptr;
  }
}

int AlsaCapture::Read(int16_t * buffer, int frames) {
  if (handle_ == nullptr) {
    return -1;
  }
  const snd_pcm_sframes_t n = snd_pcm_readi(handle_, buffer, frames);
  if (n == -EPIPE) {
    std::fprintf(stderr, "capture overrun, preparing\n");
    if (snd_pcm_prepare(handle_) < 0) {
      Close();
      return -1;
    }
    return 0;
  }
  if (n == -ESTRPIPE) {
    std::fprintf(stderr, "capture suspend, resuming\n");
    int tries = 0;
    while (snd_pcm_resume(handle_) == -EAGAIN) {
      if (++tries > 50) {
        std::fprintf(stderr, "capture resume timed out\n");
        Close();
        return -1;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    if (snd_pcm_prepare(handle_) < 0) {
      Close();
      return -1;
    }
    return 0;
  }
  if (n == -EAGAIN) {
    snd_pcm_wait(handle_, 1000);
    return 0;
  }
  if (n < 0) {
    std::fprintf(stderr, "capture read failed: %s\n", snd_strerror(static_cast<int>(n)));
    Close();
    return -1;
  }
  return static_cast<int>(n);
}

}  // namespace wheeltec_voice_offline
