#include "wheeltec_voice_offline/alsa_playback.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>
#include <utility>

#include "wheeltec_voice_offline/audio_util.hpp"

namespace wheeltec_voice_offline {
namespace {

constexpr int32_t kWriteChunkFrames = 1600;  // 100 ms at 16 kHz

bool TimeExpired(std::chrono::steady_clock::time_point deadline) {
  return std::chrono::steady_clock::now() > deadline;
}

}

AlsaPlayback::AlsaPlayback(std::string device, int sample_rate, int channels)
    : device_(std::move(device)), sample_rate_(sample_rate), channels_(channels) {}

AlsaPlayback::~AlsaPlayback() { Close(); }

bool AlsaPlayback::Open() {
  if (handle_ != nullptr) {
    return true;
  }
  int err = snd_pcm_open(&handle_, device_.c_str(), SND_PCM_STREAM_PLAYBACK, 0);
  if (err < 0) {
    std::fprintf(stderr, "cannot open playback device %s: %s\n", device_.c_str(),
                 snd_strerror(err));
    handle_ = nullptr;
    return false;
  }
  snd_pcm_hw_params_t * params = nullptr;
  snd_pcm_hw_params_alloca(&params);
  snd_pcm_hw_params_any(handle_, params);
  snd_pcm_hw_params_set_access(handle_, params, SND_PCM_ACCESS_RW_INTERLEAVED);
  snd_pcm_hw_params_set_format(handle_, params, SND_PCM_FORMAT_S16_LE);
  snd_pcm_hw_params_set_channels(handle_, params, channels_);
  unsigned int rate = static_cast<unsigned int>(sample_rate_);
  snd_pcm_hw_params_set_rate_near(handle_, params, &rate, 0);

  unsigned int buffer_time = 200000;  // 200 ms
  snd_pcm_hw_params_set_buffer_time_near(handle_, params, &buffer_time, 0);
  unsigned int period_time = 50000;   // 50 ms
  snd_pcm_hw_params_set_period_time_near(handle_, params, &period_time, 0);

  err = snd_pcm_hw_params(handle_, params);
  if (err < 0) {
    std::fprintf(stderr, "playback hw_params failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  snd_pcm_prepare(handle_);
  return true;
}

void AlsaPlayback::Close() {
  if (handle_ != nullptr) {
    snd_pcm_drop(handle_);
    snd_pcm_close(handle_);
    handle_ = nullptr;
  }
}

bool AlsaPlayback::Play(const float * samples, int32_t n, int timeout_ms) {
  abort_.store(false);
  if (!Open()) {
    return false;
  }
  const auto pcm = FloatToInt16(samples, static_cast<std::size_t>(n));
  const bool ok = WriteAll(pcm.data(), static_cast<int32_t>(pcm.size()), timeout_ms);
  if (!ok) {
    snd_pcm_drop(handle_);
    snd_pcm_prepare(handle_);
  }
  return ok;
}

bool AlsaPlayback::WriteAll(const int16_t * data, int32_t frames, int timeout_ms) {
  const auto deadline = timeout_ms > 0
                            ? std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms)
                            : std::chrono::steady_clock::time_point::max();
  int32_t written = 0;
  int consecutive_errors = 0;
  while (written < frames) {
    if (abort_.load()) {
      return false;
    }
    if (timeout_ms > 0 && TimeExpired(deadline)) {
      std::fprintf(stderr, "playback timeout after %d ms\n", timeout_ms);
      return false;
    }
    const int32_t chunk = std::min(kWriteChunkFrames, frames - written);
    const snd_pcm_sframes_t w = snd_pcm_writei(handle_, data + written, chunk);
    if (w == -EPIPE) {
      snd_pcm_prepare(handle_);
      continue;
    }
    if (w == -ESTRPIPE) {
      while (snd_pcm_resume(handle_) == -EAGAIN) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
      }
      snd_pcm_prepare(handle_);
      continue;
    }
    if (w < 0) {
      std::fprintf(stderr, "playback write failed: %s\n", snd_strerror(static_cast<int>(w)));
      if (++consecutive_errors >= 3) {
        return false;
      }
      snd_pcm_prepare(handle_);
      continue;
    }
    consecutive_errors = 0;
    written += static_cast<int32_t>(w);
  }
  snd_pcm_drain(handle_);
  return true;
}

void AlsaPlayback::Abort() {
  abort_.store(true);
  if (handle_ != nullptr) {
    snd_pcm_drop(handle_);
  }
}

}  // namespace wheeltec_voice_offline
