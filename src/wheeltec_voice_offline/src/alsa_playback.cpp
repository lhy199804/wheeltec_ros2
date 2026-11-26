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
constexpr int kWaitMs = 50;

bool TimeExpired(std::chrono::steady_clock::time_point deadline) {
  return std::chrono::steady_clock::now() > deadline;
}

}

AlsaPlayback::AlsaPlayback(std::string device, int sample_rate, int channels)
    : device_(std::move(device)), sample_rate_(sample_rate), channels_(channels) {}

AlsaPlayback::~AlsaPlayback() { Close(); }

bool AlsaPlayback::Open() {
  return OpenUntil(std::chrono::steady_clock::time_point::max());
}

bool AlsaPlayback::OpenUntil(std::chrono::steady_clock::time_point deadline) {
  if (handle_ != nullptr) {
    return true;
  }
  if (channels_ != 1) {
    std::fprintf(stderr, "playback requires mono, got %d channels\n", channels_);
    return false;
  }
  const bool has_deadline = deadline != std::chrono::steady_clock::time_point::max();
  constexpr int kAttempts = 10;
  int err = 0;
  for (int attempt = 0; attempt < kAttempts; ++attempt) {
    if (abort_.load()) {
      std::fprintf(stderr, "playback open aborted\n");
      return false;
    }
    if (has_deadline && TimeExpired(deadline)) {
      std::fprintf(stderr, "playback open timed out\n");
      return false;
    }
    err = snd_pcm_open(&handle_, device_.c_str(), SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK);
    if (err == 0) {
      break;
    }
    std::fprintf(stderr, "snd_pcm_open(%s) attempt %d failed: %s\n", device_.c_str(), attempt + 1,
                 snd_strerror(err));
    handle_ = nullptr;
    if (attempt + 1 >= kAttempts) {
      break;
    }
    int delay_ms = std::min(1000, 200 * (attempt + 1));
    if (has_deadline) {
      const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 deadline - std::chrono::steady_clock::now())
                                 .count();
      if (remaining <= 0) {
        std::fprintf(stderr, "playback open timed out\n");
        return false;
      }
      delay_ms = static_cast<int>(std::min<long long>(delay_ms, remaining));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
  }
  if (handle_ == nullptr) {
    std::fprintf(stderr, "cannot open playback device %s\n", device_.c_str());
    return false;
  }

  snd_pcm_hw_params_t * params = nullptr;
  snd_pcm_hw_params_alloca(&params);
  snd_pcm_hw_params_any(handle_, params);
  unsigned int rate = static_cast<unsigned int>(sample_rate_);
  err = snd_pcm_hw_params_set_access(handle_, params, SND_PCM_ACCESS_RW_INTERLEAVED);
  if (err < 0) {
    std::fprintf(stderr, "playback set_access failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  err = snd_pcm_hw_params_set_format(handle_, params, SND_PCM_FORMAT_S16_LE);
  if (err < 0) {
    std::fprintf(stderr, "playback set_format failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  err = snd_pcm_hw_params_set_channels(handle_, params, channels_);
  if (err < 0) {
    std::fprintf(stderr, "playback set_channels failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  err = snd_pcm_hw_params_set_rate_near(handle_, params, &rate, 0);
  if (err < 0) {
    std::fprintf(stderr, "playback set_rate failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  if (static_cast<int>(rate) != sample_rate_) {
    std::fprintf(stderr, "playback device %s does not support %d Hz (got %u Hz)\n",
                 device_.c_str(), sample_rate_, rate);
    Close();
    return false;
  }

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
  err = snd_pcm_prepare(handle_);
  if (err < 0) {
    std::fprintf(stderr, "playback prepare failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  std::fprintf(stderr, "playback opened %s at %u Hz\n", device_.c_str(), rate);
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
  if (samples == nullptr || n < 0) {
    return false;
  }
  const bool has_deadline = timeout_ms > 0;
  const auto deadline = has_deadline
                            ? std::chrono::steady_clock::now() +
                                  std::chrono::milliseconds(timeout_ms)
                            : std::chrono::steady_clock::time_point::max();
  if (!OpenUntil(deadline)) {
    return false;
  }
  if (abort_.load()) {
    snd_pcm_drop(handle_);
    snd_pcm_prepare(handle_);
    return false;
  }
  const auto pcm = FloatToInt16(samples, static_cast<std::size_t>(n));
  const bool ok = WriteAll(pcm.data(), static_cast<int32_t>(pcm.size()), deadline, has_deadline);
  if (!ok) {
    snd_pcm_drop(handle_);
    snd_pcm_prepare(handle_);
  }
  return ok;
}

bool AlsaPlayback::WriteAll(const int16_t * data, int32_t frames,
                            std::chrono::steady_clock::time_point deadline, bool has_deadline) {
  int32_t written = 0;
  int consecutive_errors = 0;
  while (written < frames) {
    if (abort_.load()) {
      return false;
    }
    if (has_deadline && TimeExpired(deadline)) {
      std::fprintf(stderr, "playback timeout\n");
      return false;
    }
    const int32_t chunk = std::min(kWriteChunkFrames, frames - written);
    const snd_pcm_sframes_t w = snd_pcm_writei(handle_, data + written, chunk);
    if (w == -EAGAIN) {
      snd_pcm_wait(handle_, kWaitMs);
      continue;
    }
    if (w == -EPIPE) {
      if (snd_pcm_prepare(handle_) < 0) {
        return false;
      }
      continue;
    }
    if (w == -ESTRPIPE) {
      int tries = 0;
      while (snd_pcm_resume(handle_) == -EAGAIN) {
        if (abort_.load() || (has_deadline && TimeExpired(deadline))) {
          return false;
        }
        if (++tries > 50) {
          std::fprintf(stderr, "playback resume timed out\n");
          return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
      }
      if (snd_pcm_prepare(handle_) < 0) {
        return false;
      }
      continue;
    }
    if (w < 0) {
      std::fprintf(stderr, "playback write failed: %s\n", snd_strerror(static_cast<int>(w)));
      if (++consecutive_errors >= 3) {
        return false;
      }
      if (snd_pcm_prepare(handle_) < 0) {
        return false;
      }
      continue;
    }
    consecutive_errors = 0;
    written += static_cast<int32_t>(w);
  }

  while (true) {
    if (abort_.load()) {
      return false;
    }
    if (has_deadline && TimeExpired(deadline)) {
      std::fprintf(stderr, "playback drain timeout\n");
      return false;
    }
    const int err = snd_pcm_drain(handle_);
    if (err == 0) {
      return true;
    }
    if (err != -EAGAIN) {
      std::fprintf(stderr, "playback drain failed: %s\n", snd_strerror(err));
      return false;
    }
    snd_pcm_wait(handle_, kWaitMs);
  }
}

void AlsaPlayback::Abort() { abort_.store(true); }

void AlsaPlayback::ResetAbort() { abort_.store(false); }

}  // namespace wheeltec_voice_offline
