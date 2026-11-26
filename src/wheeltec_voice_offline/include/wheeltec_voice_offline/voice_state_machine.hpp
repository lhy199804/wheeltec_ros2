#pragma once

namespace wheeltec_voice_offline {

enum class VoiceState { kIdle, kGreeting, kListening, kSpeaking };

// Single-threaded transition table. Callers serialize access externally.
class VoiceStateMachine {
 public:
  VoiceState state() const { return state_; }

  bool OnWake();             // idle -> greeting
  bool OnSleep();            // any -> idle
  bool OnGreetingDone();     // greeting -> listening
  bool OnSpeechRequested();  // listening/greeting -> speaking
  bool OnSpeechDone();       // speaking -> listening

 private:
  VoiceState state_{VoiceState::kIdle};
};

}  // namespace wheeltec_voice_offline
