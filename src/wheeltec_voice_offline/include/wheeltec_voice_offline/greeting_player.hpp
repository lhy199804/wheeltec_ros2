#pragma once

#include <string>
#include <vector>

#include "wheeltec_voice_offline/audio_io.hpp"

namespace wheeltec_voice_offline {

// Plays the wake-up greeting with a three-step fallback:
// pre-recorded raw PCM file -> local TTS -> skip.
class GreetingPlayer {
 public:
  GreetingPlayer(AudioSink * sink, SpeechSynth * synth);

  // Returns true when something was handed to the sink.
  bool Play(const std::string & pcm_path, const std::string & fallback_text, int timeout_ms);

  // Reads a 16 kHz mono S16LE raw PCM file. Returns empty on missing/empty file.
  static std::vector<float> ReadRawPcm16(const std::string & path);

 private:
  AudioSink * sink_;
  SpeechSynth * synth_;
};

}  // namespace wheeltec_voice_offline
