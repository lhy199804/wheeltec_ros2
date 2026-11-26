#include "wheeltec_voice_offline/greeting_player.hpp"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>

#include "wheeltec_voice_offline/audio_util.hpp"

namespace wheeltec_voice_offline {

GreetingPlayer::GreetingPlayer(AudioSink * sink, SpeechSynth * synth)
    : sink_(sink), synth_(synth) {}

std::vector<float> GreetingPlayer::ReadRawPcm16(const std::string & path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) {
    return {};
  }
  std::vector<char> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  const std::size_t samples = bytes.size() / sizeof(int16_t);
  if (samples == 0) {
    return {};
  }
  std::vector<int16_t> raw(samples);
  std::memcpy(raw.data(), bytes.data(), samples * sizeof(int16_t));
  return Int16ToFloat(raw.data(), samples);
}

bool GreetingPlayer::Play(const std::string & pcm_path,
                          const std::string & fallback_text,
                          int timeout_ms) {
  auto samples = ReadRawPcm16(pcm_path);
  if (samples.empty() && synth_ != nullptr && !fallback_text.empty()) {
    samples = synth_->Synthesize(fallback_text);
  }
  if (samples.empty()) {
    return false;
  }
  if (sink_ == nullptr) {
    return false;
  }
  if (samples.size() > static_cast<std::size_t>(INT32_MAX)) {
    return false;
  }
  return sink_->Play(samples.data(), static_cast<int32_t>(samples.size()), timeout_ms);
}

}  // namespace wheeltec_voice_offline
