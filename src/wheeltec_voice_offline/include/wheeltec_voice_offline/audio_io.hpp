#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace wheeltec_voice_offline {

// Sink for 16 kHz mono float samples in [-1, 1].
class AudioSink {
 public:
  virtual ~AudioSink() = default;

  // Blocking playback. timeout_ms <= 0 means no deadline.
  // Returns false on error, abort, or timeout.
  virtual bool Play(const float * samples, int32_t n, int timeout_ms) = 0;

  // Requests the current Play() call to stop early. Safe to call from another thread.
  virtual void Abort() = 0;
};

class SpeechSynth {
 public:
  virtual ~SpeechSynth() = default;

  // Returns 16 kHz mono samples, or an empty vector on failure.
  virtual std::vector<float> Synthesize(const std::string & text) = 0;
};

}  // namespace wheeltec_voice_offline
